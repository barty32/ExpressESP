#pragma once

#include "common.h"

#include "Request.h"
#include "Response.h"

#include <mutex>
#include <vector>

namespace express {

/**
 * Server-Sent Events endpoint. Mount it on a GET route (`app.get("/events", events)`) or call `accept()` from a handler.
 *
 * Each client connection is handed over to ESP-IDF as an async request (`httpd_req_async_handler_begin`). The
 * server then neither reads the socket nor closes it by LRU purging, so other requests can't push the stream out
 * when the server runs out of sockets. Since ESP-IDF doesn't watch these sockets, a client that went away is only
 * noticed when a send to it fails: call `heartbeat()` periodically to find such clients and to let the clients
 * detect a lost connection. The number of clients is limited (`maxClients`), the oldest one is dropped when a new one
 * connects over the limit: it gets a `close` event with the data `too_many_clients` first.
 *
 * All methods are thread-safe, events can be sent from any task.
 */
class EventSource {

  public:
	struct Client {
		uint32_t id;
		Socket socket;
		httpd_req_t* asyncReq;
		string_t tag;
	};

  protected:
	mutable std::vector<Client> _clients;
	mutable std::mutex _mutex;
	mutable uint32_t _nextId = 1;
	size_t _maxClients;

  public:

	/**
	 * @param maxClients Maximum number of simultaneously connected clients. Every client holds one socket of the
	 *   server for as long as it is connected, keep it well below `max_open_sockets`.
	 */
	explicit EventSource(size_t maxClients = 4) :
	  _maxClients(maxClients > 0 ? maxClients : 1) {}

	EventSource(const EventSource &) = delete;
	EventSource &operator=(const EventSource &) = delete;

	/**
	 * Sends an event to all clients. Clients the event can't be sent to are disconnected.
	 * @param event Event name (empty for the default "message" event).
	 * @param data Event data. Line breaks are split into several `data:` lines.
	 * @param id Event id, 0 to leave it out.
	 * @param reconnect Reconnection time for the client in ms, 0 to leave it out.
	 */
	void send(const String &event, const String &data, uint32_t id = 0, uint32_t reconnect = 0) {
		String message = EventSource::message(event, data, id, reconnect);
		this->_broadcast(message, nullptr);
	}

	#ifdef EXPRESS_USE_ARDUINOJSON
		void send(const String &event, const JsonDocument &json, uint32_t id = 0, uint32_t reconnect = 0) {
			String data;
			serializeJson(json, data);
			return this->send(event, data, id, reconnect);
		}
	#endif

	/**
	 * Sends an event only to the clients accepted with the given tag.
	 * @see send
	 */
	void sendTagged(const string_t &tag, const String &event, const String &data, uint32_t id = 0, uint32_t reconnect = 0) {
		String message = EventSource::message(event, data, id, reconnect);
		this->_broadcast(message, &tag);
	}

	/**
	 * Sends an event with empty data to all clients. Call it periodically: it shows the clients that the connection
	 * is alive and disconnects clients that went away.
	 * @param event Event name, the client must listen for it to see the heartbeat.
	 */
	void heartbeat(const String &event = "ping") {
		this->send(event, String());
	}

	/** @return Number of connected clients. */
	size_t clients() const {
		std::lock_guard<std::mutex> lock(_mutex);
		return _clients.size();
	}

	/**
	 * Makes the request an event stream and adds it as a client. The handler must not send anything else afterwards.
	 * @param tag Arbitrary value to find the client by later (`sendTagged`, `close(tag)`), e.g. a session id.
	 * @param initialMessage Formatted event(s) (see `message()`) sent before the client starts receiving broadcasts,
	 *   e.g. a snapshot of the current state.
	 * @throws std::runtime_error When sending the headers or the initial message fails.
	 */
	void accept(Request &req, Response &res, const string_t &tag = string_t(), const String &initialMessage = String()) const {
		Socket socket = req.getSocket();
		express_log_d("Adding client to EventSource, socket fd: %d", socket._socketFd);

		res.header("Content-Type", "text/event-stream");
		res.header("Cache-Control", "no-cache");
		res.header("Connection", "keep-alive");

		// The lock is held while sending the initial message, so no broadcast can get in before it
		std::lock_guard<std::mutex> lock(_mutex);

		while(_clients.size() >= _maxClients) {
			express_log_w("EventSource: too many clients, dropping the oldest one (socket fd %d)", _clients.front().socket._socketFd);
			// Tells the client why, so it can avoid reconnecting right away and pushing out another client
			String closeMessage = EventSource::message("close", "too_many_clients");
			EventSource::_sendAll(_clients.front().socket, closeMessage.c_str(), closeMessage.length());
			this->_closeClient(_clients.front());
			_clients.erase(_clients.begin());
		}

		// A comment line, so the headers go out even without an initial message
		res.write(": connected\n\n");
		if(!initialMessage.isEmpty()) {
			res.write(initialMessage);
		}

		httpd_req_t* asyncReq = nullptr;
		if(httpd_req_async_handler_begin(req.req, &asyncReq) != ESP_OK) {
			express_log_e("EventSource: httpd_req_async_handler_begin failed, closing the connection");
			httpd_sess_trigger_close(socket._server, socket._socketFd);
			return;
		}

		uint32_t id = _nextId++;
		_clients.push_back({id, socket, asyncReq, tag});

		// Fires when the server deletes the session (e.g. after close(), or when the server stops)
		res.on(Response::Events::Close, [this, id]() {
			this->_onDisconnect(id);
		});
	}

	void operator()(Request &req, Response &res, const NextFunction &next) const {
		this->accept(req, res);
	}

	/** Disconnects all clients. */
	void close() {
		std::lock_guard<std::mutex> lock(_mutex);
		for(auto &client : _clients) {
			this->_closeClient(client);
		}
		_clients.clear();
	}

	/** Disconnects the clients accepted with the given tag. */
	void close(const string_t &tag) {
		std::lock_guard<std::mutex> lock(_mutex);
		std::erase_if(_clients, [this, &tag](Client &client) {
			if(client.tag != tag) {
				return false;
			}
			this->_closeClient(client);
			return true;
		});
	}

	/**
	 * Formats an event in the event stream format.
	 * @param event Event name (empty for the default "message" event).
	 * @param data Event data. Line breaks are split into several `data:` lines.
	 * @param id Event id, 0 to leave it out.
	 * @param reconnect Reconnection time for the client in ms, 0 to leave it out.
	 * @return The event, ending with an empty line.
	 */
	static String message(const String &event, const String &data, uint32_t id = 0, uint32_t reconnect = 0) {
		String str;

		if(id) {
			str += "id: " + String(id) + '\n';
		}

		if(reconnect) {
			str += "retry: " + String(reconnect) + '\n';
		}

		if(!event.isEmpty()) {
			str += "event: " + event + '\n';
		}

		// Always end with a data line: browsers don't dispatch an event without one
		String msg = data;
		msg.replace("\r\n", "\ndata: ");
		msg.replace("\n", "\ndata: ");
		msg.replace("\r", "\ndata: ");
		str += "data: " + msg + "\n\n";

		return str;
	}

	#ifdef EXPRESS_USE_ARDUINOJSON
		static String message(const String &event, const JsonDocument &json, uint32_t id = 0, uint32_t reconnect = 0) {
			String data;
			serializeJson(json, data);
			return EventSource::message(event, data, id, reconnect);
		}
	#endif

  protected:

	void _broadcast(const String &message, const string_t* tag) {
		std::lock_guard<std::mutex> lock(_mutex);
		std::erase_if(_clients, [this, &message, tag](Client &client) {
			if(tag && client.tag != *tag) {
				return false;
			}
			if(EventSource::_sendAll(client.socket, message.c_str(), message.length())) {
				return false;
			}
			express_log_d("EventSource: send failed, removing client (socket fd %d)", client.socket._socketFd);
			this->_closeClient(client);
			return true;
		});
	}

	static bool _sendAll(const Socket &socket, const char* buf, size_t len) {
		while(len > 0) {
			int sent = httpd_socket_send(socket._server, socket._socketFd, buf, len, 0);
			if(sent <= 0) {
				return false;
			}
			buf += sent;
			len -= sent;
		}
		return true;
	}

	// Ends the async request and makes the server close the socket. The caller removes the client from the list.
	void _closeClient(Client &client) const {
		if(client.asyncReq) {
			// Gives the socket back to the server first, so it closes it the normal way
			httpd_req_async_handler_complete(client.asyncReq);
			client.asyncReq = nullptr;
		}
		httpd_sess_trigger_close(client.socket._server, client.socket._socketFd);
	}

	// The server deleted the session: only the async request is left to free
	void _onDisconnect(uint32_t id) const {
		std::lock_guard<std::mutex> lock(_mutex);
		std::erase_if(_clients, [id](Client &client) {
			if(client.id != id) {
				return false;
			}
			express_log_d("Removing client from EventSource, socket fd: %d", client.socket._socketFd);
			if(client.asyncReq) {
				httpd_req_async_handler_complete(client.asyncReq);
				client.asyncReq = nullptr;
			}
			return true;
		});
	}
};

} // namespace express
