

#include "Server.h"
#include "Response.h"

namespace express {

void Response::on(Events event, const Response::EventHandler &handler) {
	int socket = req._socket._socketFd;
	// _server._addResponseEventHandler(socket, std::forward<Response::EventHandler>(handler));
	_server._addResponseEventHandler(socket, handler);
}


} // namespace express
