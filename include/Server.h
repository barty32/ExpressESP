#pragma once

#include "common.h"

#include "Certificate.h"
#include "Request.h"
#include "Response.h"

#include <variant>

namespace express {

struct ServerOptions {
	/**
	 * Maximum number of simultaneously open connections. ESP-IDF needs 3 more sockets for each server, the sum over all
	 * servers and other users of sockets (MQTT, OTA, ...) must fit in CONFIG_LWIP_MAX_SOCKETS.
	 */
	uint16_t maxOpenSockets = 7;
	/** Stack size of the server task in bytes, all handlers run in it. */
	size_t stackSize = 16384;
};

struct SecureServerOptions : ServerOptions {
	/** Server certificate with its private key. */
	Certificate certificate;

	SecureServerOptions() {
		// TLS handshakes run in the server task as well
		stackSize = 20480;
	}
};

class Server {

  public:
	enum class Events {
		Listening,
		Close,
		Connect,
		Error,
		// Connection,
		Request,
		// CheckContinue,
		// CheckExpectation,
		// ClientError,
		// DropRequest,
		// Upgrade,
	};

  protected:

	httpd_handle_t _server = nullptr;
	RequestHandler _handler = nullptr;
	ServerOptions _options;
	uint16_t _port = 0;
	esp_event_handler_instance_t _eventHandlerInstance = nullptr;

	using EventHandler = std::function<void()>;
	using ConnectionEventHandler = std::function<void(Socket)>;
	using RequestEventHandler = std::function<void(Request &, Response &)>;
	using ErrorEventHandler = std::function<void(httpd_err_code_t)>;

	using EventHandlers = std::variant<EventHandler, ConnectionEventHandler, RequestEventHandler, ErrorEventHandler>;

	std::multimap<Events, EventHandlers> _eventHandlers;

	std::map<int, EventHandler> _responseEventHandlers;

  public:
	
	Server(RequestHandler handler) :
	  _handler(handler) {}

	/**
	 * @param options Server configuration.
	 * @param handler Function called for each request.
	 */
	Server(const ServerOptions &options, RequestHandler handler) :
	  _handler(handler),
	  _options(options) {}

	Server(const Server &) = delete;
	Server &operator=(const Server &) = delete;

	virtual ~Server() {
		Server::close();
		if(_eventHandlerInstance) {
			esp_event_handler_instance_unregister(ESP_HTTP_SERVER_EVENT, ESP_EVENT_ANY_ID, _eventHandlerInstance);
		}
	}

	virtual bool listen(uint16_t port = 80) {

		// Generate default configuration
		httpd_config_t conf = HTTPD_DEFAULT_CONFIG();

		conf.server_port = port;
		conf.stack_size = _options.stackSize;
		conf.max_open_sockets = _options.maxOpenSockets;
		conf.lru_purge_enable = true;
		conf.uri_match_fn = httpd_uri_match_wildcard;

		// Start the httpd server
		express_log_d("Starting server on port %d (httpd_start)", port);
		esp_err_t status = httpd_start(&_server, &conf);
		if(status != ESP_OK) {
			express_log_e("httpd_start failed, error: %s", esp_err_to_name(status));
			return false;
		}

		return this->_onStarted(port);
	}

	virtual void on(Events event, EventHandlers &&handler) {
		_eventHandlers.emplace(event, handler);
	}

	virtual void close() {
		if(_server != NULL) {
			express_log_d("Stopping server (httpd_stop)");
			httpd_stop(_server);
			_server = NULL;
		}
	}

  protected:

	// Common part of listen(), called once the ESP-IDF server is running
	bool _onStarted(uint16_t port) {
		_port = port;

		// Register catch-all handler
		if(!this->_idf_register_handler()) {
			this->close();
			return false;
		}

		this->_idf_register_event_handler();

		this->_triggerEvent(Events::Listening);

		return true;
	}

	bool _idf_register_handler() {
		httpd_uri_t handler = {
			.uri = "*",
			.method = (httpd_method_t)HTTP_ANY,
			.handler = this->_idf_handle_all,
			.user_ctx = this
		};
		express_log_d("Registering * URI handler (httpd_register_uri_handler)");
		if(httpd_register_uri_handler(_server, &handler) != ESP_OK) {
			express_log_e("httpd_register_uri_handler failed");
			return false;
		}
		return true;
	}

	// ESP-IDF posts ESP_HTTP_SERVER_EVENT for TLS connections as well, so this is used by both server types.
	// The handler must be registered as an instance: plain esp_event_handler_register() keeps only one argument
	// per function, so a second server would take over the events of the first one.
	bool _idf_register_event_handler() {
		if(_eventHandlerInstance) {
			return true;
		}
		esp_event_loop_create_default();
		return esp_event_handler_instance_register(
			ESP_HTTP_SERVER_EVENT,
			ESP_EVENT_ANY_ID,
			this->_idf_handle_event,
			this,
			&_eventHandlerInstance
		) == ESP_OK;
	}

	// Server events are global in ESP-IDF, this tells whether a connection belongs to this server
	bool _ownsSocket(int socketFd) const {
		sockaddr_storage addr;
		socklen_t len = sizeof(addr);
		if(getsockname(socketFd, (sockaddr*)&addr, &len) != 0) {
			return false;
		}
		const uint16_t port = addr.ss_family == AF_INET6 ?
			((sockaddr_in6*)&addr)->sin6_port :
			((sockaddr_in*)&addr)->sin_port;
		return ntohs(port) == _port;
	}

	static esp_err_t _idf_handle_all(httpd_req_t* req) {
		express_log_d("Handling idf request for path %s", req->uri);
		if(req == nullptr || req->user_ctx == nullptr) {
			express_log_e("Invalid request or user_ctx is null");
			return ESP_FAIL;
		}
		Server* server = static_cast<Server*>(req->user_ctx);
		if(!server->_handler) {
			express_log_w("No server handler defined");
			return ESP_FAIL;
		}

		auto request = std::make_unique<Request>(req);
		auto response = std::make_unique<Response>(*server, *request);

		server->_triggerEvent(Events::Request, *request, *response);

		NextFunction next([&response](const String &error) {
			express_log_d("Executing fallback next handler");
			if(!error.isEmpty()) {
				// httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, error.c_str());
				response->status(500).send(error);
			}
			else {
				// httpd_resp_send_404(req);
				response->status(404).send("Not found");
			}
		});
		express_log_d("Calling server handler");
		try {
			server->_handler(*request, *response, next);
		}
		// An uncaught exception must still answer the request, otherwise the client waits until it times out
		catch(const std::exception &e) {
			express_log_e("Exception in server handler: %s", e.what());
			return Server::_sendServerError(*response, e.what());
		}
		catch(...) {
			express_log_e("Unknown exception in server handler");
			return Server::_sendServerError(*response, "Internal Server Error");
		}
		express_log_d("Handler finished");
		return ESP_OK;
	}

	// Answers a request whose handler threw. Never throws itself: the exception often means that the client is gone, so
	// sending the error fails as well. ESP_FAIL makes ESP-IDF close the connection.
	static esp_err_t _sendServerError(Response &response, const char* message) noexcept {
		if(response.headersSent()) {
			// The response is incomplete, closing the connection is the only way to tell the client
			return ESP_FAIL;
		}
		try {
			response.type("text/plain").status(500).send(String(message));
			return ESP_OK;
		}
		catch(...) {
			express_log_w("Failed to send the error response");
			return ESP_FAIL;
		}
	}

	static void _idf_handle_event(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
		Server* server = static_cast<Server*>(arg);
		if(event_base != ESP_HTTP_SERVER_EVENT || !server) {
			return;
		}
		switch(event_id) {
			case HTTP_SERVER_EVENT_ERROR:
				server->_triggerEvent(Events::Error, *(httpd_err_code_t*)event_data);
				break;

			case HTTP_SERVER_EVENT_STOP:
				server->_triggerEvent(Events::Close);
				break;

			case HTTP_SERVER_EVENT_ON_CONNECTED: {
				int socketFd = *(int*)event_data;
				if(!server->_ownsSocket(socketFd)) {
					break;
				}
				express_log_d("Client connected, socket fd: %d", socketFd);
				Socket socket(server->_server, socketFd);
				server->_triggerEvent(Events::Connect, socket);
				break;
			}

			case HTTP_SERVER_EVENT_DISCONNECTED: {
				int socketFd = *(int*)event_data;
				express_log_d("Client disconnected, socket fd: %d", socketFd);
				auto handlers = server->_responseEventHandlers.equal_range(socketFd);
				for(auto it = handlers.first; it != handlers.second; ++it) {
					it->second();
				}
				server->_responseEventHandlers.erase(socketFd);
				break;
			}
		}
	}

	void _triggerEvent(Events event, auto ...args) {
		auto handlers = this->_eventHandlers.equal_range(event);
		for(auto it = handlers.first; it != handlers.second; ++it) {
			std::visit([&](auto &&handler) {
				using HandlerType = std::decay_t<decltype(handler)>;

				// Safely check if the currently active variant can be invoked with these arguments
				if constexpr(std::is_invocable_v<HandlerType, decltype(args)...>) {
					handler(std::forward<decltype(args)>(args)...);
				}
				else {
					// static_assert(false, "Incompatible event handler signature.");
					express_log_e("Bad variant access: Incompatible event handler signature.");
				}
			}, it->second);
			// try {
			// 	std::get<std::function<void(decltype(args)...)>>(it->second)(args...);
			// }
			// catch(const std::bad_variant_access &e) {
			// 	express_log_e("Bad variant access for event handler: %s", e.what());
			// }
		}
	}

  public:

	void _addResponseEventHandler(int socketFd, const EventHandler &handler) {
		this->_responseEventHandlers.emplace(socketFd, handler);
	}
};

/**
 * HTTPS server. It needs a certificate, `listen()` fails without a valid one.
 * @see Certificate
 */
class SecureServer : public Server {

  protected:
	Certificate _certificate;

  public:

	/**
	 * @param options Server configuration, including the certificate.
	 * @param handler Function called for each request.
	 */
	SecureServer(const SecureServerOptions &options, RequestHandler handler) :
	  Server(options, handler),
	  _certificate(options.certificate) {}

	bool listen(uint16_t port = 443) override {

		// ESP-IDF only parses the certificate during a handshake, a bad one would make every connection fail
		if(!_certificate.isValid()) {
			express_log_e("Cannot start the HTTPS server without a valid certificate");
			return false;
		}

		// Generate default configuration
		httpd_ssl_config_t conf = HTTPD_SSL_CONFIG_DEFAULT();

		conf.port_secure = port;
		conf.httpd.stack_size = _options.stackSize;
		conf.httpd.max_open_sockets = _options.maxOpenSockets;
		conf.httpd.lru_purge_enable = true;
		conf.httpd.uri_match_fn = httpd_uri_match_wildcard;

		// Setup certificates (ESP-IDF makes its own copy)
		conf.servercert = _certificate.cert().data();
		conf.servercert_len = _certificate.cert().size();

		conf.prvtkey_pem = _certificate.key().data();
		conf.prvtkey_len = _certificate.key().size();

		// Start the httpd server
		express_log_d("Starting server on port %d (httpd_ssl_start)", port);
		esp_err_t status = httpd_ssl_start(&_server, &conf);
		if(status != ESP_OK) {
			express_log_e("httpd_ssl_start failed, error: %s", esp_err_to_name(status));
			return false;
		}

		return this->_onStarted(port);
	}

	void close() override {
		if(_server != NULL) {
			express_log_d("Stopping server (httpd_ssl_stop)");
			httpd_ssl_stop(_server);
			_server = NULL;
		}
	}
};

} // namespace express
