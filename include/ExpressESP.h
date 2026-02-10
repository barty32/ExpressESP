#pragma once

#include "common.h"

#include "Request.h"
#include "Response.h"
#include "Router.h"

namespace express {

class Application {

	std::map<String, String> _settings;

  public:
	Router router;
	Application* parent = nullptr;
	String mountpath = "/";

	Application() {}

	void init() {
	}

	// Sorry for this macro, but it is more manageable to define it like this ¯\_(ツ)_/¯
	#define HTTP_HANDLER(method)                                    \
		template <HandlerLike... H>                                 \
		Application &method(const String &path, H &&... handlers) { \
			this->route(path).method(std::forward<H>(handlers)...); \
			return *this;                                           \
		}                                                           \
		template <HandlerLike... H>                                 \
		Application &method(H &&... handlers) {                     \
			return this->method("/", std::forward<H>(handlers)...); \
		}

	HTTP_HANDLER(all);
	HTTP_HANDLER(delete_);
	HTTP_HANDLER(get);
	HTTP_HANDLER(head);
	HTTP_HANDLER(post);
	HTTP_HANDLER(put);
	HTTP_HANDLER(connect);
	HTTP_HANDLER(options);
	HTTP_HANDLER(trace);
	HTTP_HANDLER(patch);

	#undef HTTP_HANDLER

	template <HandlerLike... H>
	Application &on(httpd_method_t method, const String &path, H &&... handlers) {
		this->route(path).on(method, std::forward<H>(handlers)...);
		return *this;
	}

	template <HandlerLike... H>
	Application &on(httpd_method_t method, H &&... handlers) {
		return this->on(method, "/", std::forward<H>(handlers)...);
	}

	template <HandlerLike... H>
	Application &use(const String &path, H &&... handlers) {
		router.use(path, std::forward<H>(handlers)...);
		return *this;
	}

	template <HandlerLike... H>
	Application &use(H &&... handlers) {
		return this->use("/", std::forward<H>(handlers)...);
	}

	Application &use(const String &path, Application &app) {
		app.mountpath = path;
		app.parent = this;
		router.use(path, [&app](Request &req, Response &res, const NextFunction &next) {
			app.handle(req, res, next);
		});
		// app.emit("mount", this);
		return *this;
	}

	Route &route(const String &path) {
		return router.route(path);
	}

	bool enabled(const String &setting) const {
		String val = this->get(setting);
		val.toLowerCase();
		return (val == "true" || val == "1" || val == "yes" || val == "on");
	}

	bool disabled(const String &setting) const {
		return !this->enabled(setting);
	}

	Application &enable(const String &setting) {
		return this->set(setting, "true");
	}

	Application &disable(const String &setting) {
		return this->set(setting, "false");
	}

	String get(const String &setting) const {
		auto it = _settings.find(setting);
		if(it != _settings.end()) {
			return it->second;
		}
		return "";
	}

	String set(const String &setting) const {
		return this->get(setting);
	}

	Application &set(const String &setting, const String &value) {
		_settings[setting] = value;

		// trigger matched settings
		// switch(setting) {
		// 	case 'etag':
		// 		this.set('etag fn', compileETag(val));
		// 		break;
		// 	case 'query parser':
		// 		this.set('query parser fn', compileQueryParser(val));
		// 		break;
		// 	case 'trust proxy':
		// 		this.set('trust proxy fn', compileTrust(val));

		// 		// trust proxy inherit back-compat
		// 		Object.defineProperty(this.settings, trustProxyDefaultSymbol, {
		// 			configurable: true,
		// 			value: false
		// 		});

		// 		break;
		// }
		return *this;
	}

	String path() const {
		return parent ? parent->path() + mountpath : "";
	}

	void listen(uint16_t port) {

	}

	void handle(Request &req, Response &res, const NextFunction &callback) {
		log_d("Application handler called");

		// if(this.get("x-powered-by")) {
		// 	res.header("X-Powered-By", "ExpressESP");
		// }
		req.app = this;
		res.app = this;
		router.handle(req, res, callback);
	}
};


static inline Application express() {
	return Application();
}


static inline RequestHandler json() {
	return [](Request &req, Response &res, const NextFunction &next) {
		if(req.get("Content-Type").indexOf("application/json") < 0) {
			return next();
		}
		#ifdef EXPRESS_USE_ARDUINOJSON
			log_d("Executing json middleware");
			size_t len = req.payloadLength() + 1;
			char* buf = new char[len];
			if(!buf) {
				res.sendStatus(413);
				return;
			}
			req.readPayload(buf, len);
			buf[len - 1] = '\0';

			JsonDocument doc;
			deserializeJson(doc, buf, len);
			req.body = std::move(doc);
			delete[] buf;
		#endif
		next();
	};
}


// class JsonRequest : public Request {
//   public:
// 	// json body

// 	int body() {

// 	}
// };

class Server {

  protected:

	httpd_handle_t _server = nullptr;
	RequestHandler _handler = nullptr;

  public:
	Server(RequestHandler handler) :
	  _handler(handler) {}

	virtual ~Server() {
		this->close();
	}

	bool listen(uint16_t port) {

		// Generate default configuration
		httpd_config_t conf = HTTPD_DEFAULT_CONFIG();

		conf.server_port = port;
		conf.stack_size = 65535;
		conf.uri_match_fn = httpd_uri_match_wildcard;

		// Start the httpd server
		log_d("Starting server on port %d (httpd_start)", port);
		if(httpd_start(&_server, &conf) != ESP_OK) {
			log_e("httpd_start failed");
			return false;
		}

		httpd_uri_t handler = {
			.uri = "*",
			.method = (httpd_method_t)HTTP_ANY,
			.handler = this->_idf_handle_all,
			.user_ctx = this
		};
		log_d("Registering * URI handler (httpd_register_uri_handler)");
		if(httpd_register_uri_handler(_server, &handler) != ESP_OK) {
			log_e("httpd_register_uri_handler failed");
			this->close();
			return false;
		}

		return true;
	}

	void close() {
		if(_server != NULL) {
			log_d("Stopping server (httpd_stop)");
			httpd_stop(_server);
			_server = NULL;
		}
	}

  protected:

	// HTTPServer &get(const String &path, const std::function<void(Request* req, Response* res, NextFunction next)> handlers) {

	// 	const auto fn = [handlers](httpd_req_t* req) {
	// 		// Request request;
	// 		// Response response;
	// 		// handlers(&request, &response, []() {
	// 		// 	//next function does nothing for now
	// 		// });

	// 		return ESP_OK;
	// 	};

	// 	// const httpd_uri_t handler = {
	// 	// 	.uri = path.c_str(),
	// 	// 	.method = HTTP_GET,
	// 	// 	// .handler = this->_handler,
	// 	// 	.handler = [](httpd_req_t* req) -> esp_err_t {
	// 	// 		HTTPServer* thisPtr = static_cast<HTTPServer*>(req->user_ctx);
	// 	// 		return thisPtr->_handler(req);
	// 	// 	},
	// 	// 	.user_ctx = this
	// 	// };
	// 	httpd_uri_t handler = this->_createUriHandler(path, HTTP_GET);

	// 	//this function does make a copy of httpd_uri_t struct internally
	// 	httpd_register_uri_handler(server, &handler);

	// 	return *this;
	// }

	static esp_err_t _idf_handle_all(httpd_req_t* req) {
		log_d("Handling idf request for path %s", req->uri);
		if(req == nullptr || req->user_ctx == nullptr) {
			log_e("Invalid request or user_ctx is null");
			return ESP_FAIL;
		}
		Server* server = static_cast<Server*>(req->user_ctx);
		if(!server->_handler) {
			log_w("No server handler defined");
			return ESP_FAIL;
		}

		auto request = std::make_unique<Request>(req);
		auto response = std::make_unique<Response>(*request);

		NextFunction next([req](const String &error) {
			log_d("Executing fallback next handler");
			if(!error.isEmpty()) {
				httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, error.c_str());
			}
			else {
				httpd_resp_send_404(req);
			}
		});
		log_d("Calling server handler");
		server->_handler(*request, *response, next);
		log_d("Handler finished");
		return ESP_OK;
	}

	// httpd_uri_t _createUriHandler(const String &path, httpd_method_t method) {
	// 	httpd_uri_t handler = {
	// 		.uri = path.c_str(),
	// 		.method = method,
	// 		.handler = [](httpd_req_t* req) -> esp_err_t {
	// 			HTTPServer* thisPtr = static_cast<HTTPServer*>(req->user_ctx);
	// 			return thisPtr->_handler(req);
	// 		},
	// 		.user_ctx = this
	// 	};
	// 	return handler;
	// }
};

class HTTPSServer {

  protected:

	httpd_handle_t server = NULL;

  public:

	bool listen(uint16_t port) {
		// Start the httpd server
		// ESP_LOGI(TAG, "Starting server");

		httpd_ssl_config_t conf = HTTPD_SSL_CONFIG_DEFAULT();

		conf.httpd.server_port = port;

		// extern const unsigned char servercert_start[] asm("_binary_servercert_pem_start");
		// extern const unsigned char servercert_end[] asm("_binary_servercert_pem_end");
		// conf.servercert = servercert_start;
		// conf.servercert_len = servercert_end - servercert_start;

		// extern const unsigned char prvtkey_pem_start[] asm("_binary_prvtkey_pem_start");
		// extern const unsigned char prvtkey_pem_end[] asm("_binary_prvtkey_pem_end");
		// conf.prvtkey_pem = prvtkey_pem_start;
		// conf.prvtkey_len = prvtkey_pem_end - prvtkey_pem_start;

		// #if CONFIG_EXAMPLE_ENABLE_HTTPS_USER_CALLBACK
		// 		conf.user_cb = https_server_user_callback;
		// #endif
		esp_err_t ret = httpd_ssl_start(&server, &conf);
		if(ESP_OK != ret) {
			// ESP_LOGI(TAG, "Error starting server!");
			return false;
		}

		// Set URI handlers
		// ESP_LOGI(TAG, "Registering URI handlers");
		// httpd_register_uri_handler(server, &root);
		return true;
	}
};


class HTTP {

  public:

	static Server &createServer(int options, RequestHandler requestListener) {
		log_d("Creating Server instance");
		Server* s = new Server(requestListener);
		return *s;
	}

	static Server &createServer(int options, Application &app) {
		return HTTP::createServer(options, [&app](Request &req, Response &res, const NextFunction &next) {
			log_d("Calling app handler from server");
			app.handle(req, res, next);
		});
	}

	static Server &createServer(RequestHandler requestListener) {
		return HTTP::createServer(0, requestListener);
	}

	static Server &createServer(Application &app) {
		return HTTP::createServer(0, app);
	}

	//after calling this function the server reference is no longer valid
	static void deleteServer(Server &server) {
		delete &server;
	}

	static HTTPSServer createSecureServer() {
		return HTTPSServer();
	}
};

//esp-idf functions
/*
int a() {

	Router r;


	r.route("/test")
		.all([](Request &req, Response &res, NextFunction next) {
			//blabla
			next(); }, [](Request &req, Response &res, NextFunction next) {
			//blabla
		})
		.get([](Request &req, Response &res, NextFunction next) {
			//blabla
			// res.json(req.body.user);
			
		});
		// .post([](Request &req, Response &res, NextFunction next) {
		// 	next("not implemented");
		// });
	
	  

	esp_err_t httpd_start(httpd_handle_t * handle, const httpd_config_t* config);
	esp_err_t httpd_stop(httpd_handle_t handle);

	esp_err_t httpd_register_uri_handler(httpd_handle_t handle, const httpd_uri_t* uri_handler);
	esp_err_t httpd_unregister_uri_handler(httpd_handle_t handle, const char* uri, httpd_method_t method);

	esp_err_t httpd_unregister_uri(httpd_handle_t handle, const char* uri);

	esp_err_t httpd_register_err_handler(httpd_handle_t handle, httpd_err_code_t error, httpd_err_handler_func_t handler_fn);

	esp_err_t httpd_sess_set_recv_override(httpd_handle_t hd, int sockfd, httpd_recv_func_t recv_func);
	esp_err_t httpd_sess_set_send_override(httpd_handle_t hd, int sockfd, httpd_send_func_t send_func);
	esp_err_t httpd_sess_set_pending_override(httpd_handle_t hd, int sockfd, httpd_pending_func_t pending_func);

	esp_err_t httpd_req_async_handler_begin(httpd_req_t * r, httpd_req_t * *out);
	esp_err_t httpd_req_async_handler_complete(httpd_req_t * r);
	int httpd_req_to_sockfd(httpd_req_t * r);
	int httpd_req_recv(httpd_req_t * r, char* buf, size_t buf_len);
	size_t httpd_req_get_hdr_value_len(httpd_req_t * r, const char* field);
	esp_err_t httpd_req_get_hdr_value_str(httpd_req_t * r, const char* field, char* val, size_t val_size);
	size_t httpd_req_get_url_query_len(httpd_req_t * r);
	esp_err_t httpd_req_get_url_query_str(httpd_req_t * r, char* buf, size_t buf_len);
	esp_err_t httpd_query_key_value(const char* qry, const char* key, char* val, size_t val_size);
	esp_err_t httpd_req_get_cookie_val(httpd_req_t * req, const char* cookie_name, char* val, size_t* val_size);

	bool httpd_uri_match_wildcard(const char* uri_template, const char* uri_to_match, size_t match_upto);

	esp_err_t httpd_resp_send(httpd_req_t * r, const char* buf, ssize_t buf_len);
	esp_err_t httpd_resp_send_chunk(httpd_req_t * r, const char* buf, ssize_t buf_len);
	esp_err_t httpd_resp_sendstr(httpd_req_t * r, const char* str);
	esp_err_t httpd_resp_sendstr_chunk(httpd_req_t * r, const char* str);
	esp_err_t httpd_resp_set_status(httpd_req_t * r, const char* status);
	esp_err_t httpd_resp_set_type(httpd_req_t * r, const char* type);
	esp_err_t httpd_resp_set_hdr(httpd_req_t * r, const char* field, const char* value);
	esp_err_t httpd_resp_send_err(httpd_req_t * req, httpd_err_code_t error, const char* msg);
	esp_err_t httpd_resp_send_custom_err(httpd_req_t * req, const char* status, const char* msg);
	esp_err_t httpd_resp_send_404(httpd_req_t * r);
	esp_err_t httpd_resp_send_408(httpd_req_t * r);
	esp_err_t httpd_resp_send_500(httpd_req_t * r);

	int httpd_send(httpd_req_t * r, const char* buf, size_t buf_len);
	int httpd_socket_send(httpd_handle_t hd, int sockfd, const char* buf, size_t buf_len, int flags);
	int httpd_socket_recv(httpd_handle_t hd, int sockfd, char* buf, size_t buf_len, int flags);

	void* httpd_sess_get_ctx(httpd_handle_t handle, int sockfd);
	void httpd_sess_set_ctx(httpd_handle_t handle, int sockfd, void* ctx, httpd_free_ctx_fn_t free_fn);
	void* httpd_sess_get_transport_ctx(httpd_handle_t handle, int sockfd);
	void httpd_sess_set_transport_ctx(httpd_handle_t handle, int sockfd, void* ctx, httpd_free_ctx_fn_t free_fn);
	void* httpd_get_global_user_ctx(httpd_handle_t handle);
	void* httpd_get_global_transport_ctx(httpd_handle_t handle);
	esp_err_t httpd_sess_trigger_close(httpd_handle_t handle, int sockfd);
	esp_err_t httpd_sess_update_lru_counter(httpd_handle_t handle, int sockfd);
	esp_err_t httpd_get_client_list(httpd_handle_t handle, size_t* fds, int* client_fds);
	esp_err_t httpd_queue_work(httpd_handle_t handle, httpd_work_fn_t work, void* arg);

	esp_err_t httpd_ws_recv_frame(httpd_req_t * req, httpd_ws_frame_t * pkt, size_t max_len);
	esp_err_t httpd_ws_send_frame(httpd_req_t * req, httpd_ws_frame_t * pkt);
	esp_err_t httpd_ws_send_frame_async(httpd_handle_t hd, int fd, httpd_ws_frame_t* frame);
	httpd_ws_client_info_t httpd_ws_get_fd_info(httpd_handle_t hd, int fd);
	esp_err_t httpd_ws_send_data(httpd_handle_t handle, int socket, httpd_ws_frame_t* frame);
	esp_err_t httpd_ws_send_data_async(httpd_handle_t handle, int socket, httpd_ws_frame_t* frame, transfer_complete_cb callback, void* arg);
}*/

}// namespace espserver

