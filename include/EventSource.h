#pragma once

#include "common.h"

#include "Request.h"
#include "Response.h"

namespace express {

class EventSource {

	mutable std::vector<Socket> _clients;

  public:

	void close();

	void send(const String &event, const String &data, uint32_t id = 0, uint32_t reconnect = 0) {
		String message = _createEventMessage(data, event, id, reconnect);

		for(const auto &client : _clients) {
			client.send(message.c_str(), message.length());
		}
	}

	#ifdef EXPRESS_USE_ARDUINOJSON
		void send(const String &event, const JsonDocument &json, uint32_t id = 0, uint32_t reconnect = 0) {
			String data;
			serializeJson(json, data);
			return this->send(event, data, id, reconnect);
		}
	#endif

	size_t clients() const {
		return _clients.size();
	}

	void operator()(Request &req, Response &res, const NextFunction &next) const {
		express_log_d("Adding client to EventSource, socket fd: %d", req.getSocket()._socketFd);
		_clients.emplace_back(req.getSocket());
		res.on(Response::Events::Close, [this, socket = req.getSocket()]() {
			express_log_d("Removing client from EventSource, socket fd: %d", socket._socketFd);
			std::erase(_clients, socket);
		});
		res.header("Content-Type", "text/event-stream");
		res.header("Cache-Control", "no-cache");
		res.header("Connection", "keep-alive");
		res.write("data : Connected to server\n\n");
	}

	// operator RequestHandler() const {
	// 	return [this](Request &req, Response &res, const NextFunction &next) {
	// 		_clients.emplace_back(req.getSocket());
	// 		res.on(Response::Events::Close, [this, socket = req.getSocket()]() {
	// 			// std::erase(_clients, socket);
	// 		});
	// 		res.header("Content-Type", "text/event-stream");
	// 		res.header("Cache-Control", "no-cache");
	// 		res.header("Connection", "keep-alive");
	// 		res.write("data : Connected to server\n\n");
	// 	};
	// }


  protected:

	static String _createEventMessage(const String &message, const String &event, uint32_t id, uint32_t reconnect) {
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

		if(message.isEmpty()) {
			return str;
		}

		String msg = message;
		msg.replace("\r\n", "\ndata: ");
		msg.replace("\n", "\ndata: ");
		msg.replace("\r", "\ndata: ");
		str += "data: " + msg + "\n\n";

		return str;
	}
};

} // namespace express
