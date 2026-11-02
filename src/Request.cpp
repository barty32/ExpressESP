

#include "Request.h"

namespace express {

int RequestBodyStream::available() {
	return request.req->content_len - bytesRead;
}

int RequestBodyStream::read() {
	byte buf[1];
	size_t result = this->readBytes((char*)buf, 1);
	return buf[0];
}

int RequestBodyStream::peek() {
	// Implementation for peeking at the next byte in the request body
	//TODO
	return 0;
}

size_t RequestBodyStream::readBytes(char *buffer, size_t length) {
	size_t bytesReadNow = request.readPayload(buffer, length);
	bytesRead += bytesReadNow;
	return bytesReadNow;
}

} // namespace express
