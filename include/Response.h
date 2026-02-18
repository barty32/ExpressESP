#pragma once

#include "common.h"
#include <list>
#include "Request.h"
#include "case_insensitive"

namespace express {

class Response {

	bool _headersSent = false;
	int _statusCode = 200;
	case_insensitive_multimap<String, String> _headers;

  public:
	const Request &req;
	Application* app = nullptr;

	Response(const Request &request) :
	  req(request) {}

	bool headersSent() const {
		return _headersSent;
	}

	Response &status(int code) {
		if(code < 100 || code > 999) {
			throw std::out_of_range("Invalid status code");
		}
		_statusCode = code;
		return *this;
	}

	Response &sendStatus(int code) {
		const char* msg = getStatusMessage(code);
		String body = msg ? msg : String(code);
		this->status(code);
		this->type("text/plain");
		return this->send(body);
	}

	Response &send(const String &body) {
		if(!this->hasHeader("Content-Type")) {
			this->type("text/html");
			//TODO: handle charset
		}
		return this->send(body.c_str(), body.length());
	}

	Response &send(const void* buf, size_t len) {

		if(!this->hasHeader("Content-Type")) {
			this->type("application/octet-stream");
		}

		String contentType;
		// This key really shouldn't be there multiple times, but let's handle it just in case
		auto it = _headers.equal_range("Content-Type");
		if(it.first != it.second) {
			//return the last occurence
			contentType = (--it.second)->second; //equal_range second iterator points to the element after the last matching one
			//remove it from headers because it is set by httpd_resp_set_type
			_headers.erase(it.first, it.second);
		}

		// for(auto it : _headers) {
		// 	const String &field = it.first;
		// 	const auto &value = it.second;
		// 	if(std::holds_alternative<String>(value)) {
		// 		httpd_resp_set_hdr(req.req, field.c_str(), std::get<String>(value).c_str());
		// 	}
		// 	else if(std::holds_alternative<std::list<String>>(value)) {
		// 		const std::list<String> &values = std::get<std::list<String>>(value);
		// 		for(const String &v : values) {
		// 			httpd_resp_set_hdr(req.req, field.c_str(), v.c_str());
		// 		}
		// 	}
		// }

		//TODO: handle if in _headers is Content-Length
		this->set("Content-Length", String(len));

		//TODO: ETag, freshness

		// strip irrelevant headers
		if(_statusCode == 204 || _statusCode == 304) {
			this->removeHeader("Content-Type");
			this->removeHeader("Content-Length");
			this->removeHeader("Transfer-Encoding");
			len = 0;
		}

		// alter headers for 205
		if(_statusCode == 205) {
			this->set("Content-Length", "0");
			this->removeHeader("Transfer-Encoding");
			len = 0;
		}

		// skip body for HEAD
		if(req.method == HTTP_HEAD) {
			len = 0;
		}
		
		this->end(buf, len);
		return *this;
	}

	Response &send(Stream &stream, size_t len) {
		//TODO: do this properly
		if(!this->hasHeader("Content-Type")) {
			this->type("application/octet-stream");
		}
		// this->header("Content-Length", String(len));
		this->header("Transfer-Encoding", "chunked");
		this->end();
		while(stream.available()) {
			char buffer[1024];
			size_t toRead = std::min((int)sizeof(buffer), stream.available());
			size_t read = stream.readBytes(buffer, toRead);
			String chunkHeader = String(read, HEX) + "\r\n";
			this->_idf_send(chunkHeader.c_str(), chunkHeader.length());
			this->_idf_send(buffer, read);
			this->_idf_send("\r\n", 2);
		}
		this->_idf_send("0\r\n\r\n", 5);
		return *this;
	}

	#ifdef EXPRESS_USE_ARDUINOJSON
		Response& send(const JsonDocument& json) {
			return this->json(json);
		}

		Response &json(const JsonDocument &json) {
			if(!this->hasHeader("Content-Type")) {
				this->type("application/json");
			}
			String body;
			serializeJson(json, body);
			return this->send(body);
		}
	#endif

	void sendFile(FS& fs, const String& path) {
		File file = fs.open(path, "r");
		this->sendFile(file, path);
	}

	void sendFile(File file, const String &path) {
		if(!file) {
			log_e("Failed to open file: %s", path.c_str());
			return;
		}
		size_t size = file.size();
		// this->set("Content-Length", String(size));
		if(!this->hasHeader("Content-Type")) {
			String type = "application/octet-stream";
			String extension = path.substring(path.lastIndexOf('.') + 1);
			if(extension == "html") {
				type = "text/html";
			}
			else if(extension == "css") {
				type = "text/css";
			}
			else if(extension == "js") {
				type = "application/javascript";
			}
			this->type(type);
		}
		this->send(file, size);
		file.close();
	}

	void download(FS &fs, const String &path) {
	}

	void download(FS& fs, const String &path, const String &filename) {
	}

	Response &contentType(const String &type) {
		return this->type(type);
	}

	Response &type(const String &type) {
		// String mime_contentType(const String &type) {
		// 	if(type.isEmpty() || type.indexOf('/') >= 0) {
		// 		return type;
		// 	}
		// }
		// String mime = this->mime_contentType(type);
		// return this->set("Content-Type", !mime.isEmpty() ? mime : "application/octet-stream");
		//TODO: handle mime type lookup
		//the problem is that the whole mime database is around ~200kB, which is a bit too much for MCU
		return this->set("Content-Type", type);
	}

	Response &format() {
		//TBD
		return *this;
	}

	Response &attachment(const String &filename = "") {
		//TBD
		return *this;
	}

	//set a single header. if it exists, it is replaced
	Response &set(const String &field, const String &value) {
		return this->setHeader(field, value);
	}

	//set the same header multiple times
	Response &set(const String &field, const std::list<String> &values) {
		//TODO: check if Content-Type is not a list
		return this->setHeader(field, values);
	}

	//set multiple headers at once. it should be a container of std::pair
	template <
		typename Container,
		typename = std::enable_if_t<
			std::is_convertible_v<typename Container::value_type, std::pair<String, String>>
		>
	>
	Response &set(const Container &fields) {
		return this->setHeaders(fields);
	}

	Response &header(const String &field, const String &value) {
		return this->set(field, value);
	}

	Response &headers(const std::map<String, String> &fields) {
		return this->set(fields);
	}

	//get a single header. if multiple headers with the same name exist, returns the first one
	String get(const String &field) const {
		return this->getHeader(field);
	}

	std::list<String> getAll(const String &field) const {
		std::list<String> result;
		auto range = _headers.equal_range(field);
		for(auto it = range.first; it != range.second; ++it) {
			result.push_back(it->second);
		}
		return result;
	}

	Response &clearCookie(const String &name) {
		//TBD
		return *this;
	}

	Response &cookie() {
		//TBD
		return *this;
	}

	Response &location(const String &url) {
		//TODO: encode url
		String encoded = encodeUrl(url);
		this->set("Location", encoded);
		return *this;
	}

	void redirect(const String &url) {
		this->redirect(302, url);
	}

	void redirect(int status, const String &url) {
		//TBD
	}

	void render(const String &view, ...) {
		//TBD
	}

	Response &vary(const String &field) {
		//TBD
		return *this;
	}

	Response &append(const String &field, const String &value) {
		std::list<String> current = this->getAll(field);
		current.push_back(value);
		this->set(field, current);
		return *this;
	}


	//low level (nodejs OutgoingMessage)


	//set a single header. if it exists, it is replaced
	Response &setHeader(const String &field, const String &value) {
		//validate field
		//validate value
		// _headers[field] = value;
		_headers.erase(field);
		_headers.insert({field, value});
		return *this;
	}

	//set the same header multiple times
	Response &setHeader(const String &field, const std::list<String> &values) {
		// _headers[field] = values;
		for(const auto &v : values) {
			_headers.insert({field, v});
		}
		return *this;
	}

	template <
		typename Container,
		typename = std::enable_if_t<
			std::is_convertible_v<typename Container::value_type, std::pair<String, String>>
		>
	>
	Response &setHeaders(const Container &headers) {
		//TODO: proper implementation
		for(auto it : headers) {
			this->set(it.first, it.second);
		}
		return *this;
	}

	Response &appendHeader(const String &name, const String &value) {
		_headers.insert({name, value});
		return *this;
	}

	template <
		typename Container,
		typename = std::enable_if_t<
			std::is_convertible_v<typename Container::value_type, String>
		>
	>
	Response &appendHeader(const String &name, const Container &values) {
		for (const auto &v : values) {
			_headers.insert({name, v});
		}
		return *this;
	}

	//get a single header. if multiple headers with the same name exist, returns the first one
	String getHeader(const String &name) const {
		auto it = _headers.find(name);
		if(it != _headers.end()) {
			return it->second;
		}
		return "";
	}

	const case_insensitive_multimap<String, String>& getHeaders() const {
		return _headers;
	}

	case_insensitive_set<String> getHeaderNames() const {
		case_insensitive_set<String> keys;
		for(const auto &it : _headers) {
			keys.insert(it.first);
		}
		return keys;
	}

	bool hasHeader(const String &name) const {
		//TODO: validate name
		return _headers.find(name) != _headers.end();
	}


	void removeHeader(const String &name) {
		//TODO: validate name

		// switch(key) {
		// 	case 'connection':
		// 		this._removedConnection = true;
		// 		break;
		// 	case 'content-length':
		// 		this._removedContLen = true;
		// 		break;
		// 	case 'transfer-encoding':
		// 		this._removedTE = true;
		// 		break;
		// 	case 'date':
		// 		this.sendDate = false;
		// 		break;
		// }
		_headers.erase(name);
	}

	void end() {
		this->end(nullptr, 0);
	}

	void end(const void* buf, size_t len) {

		try {
			String httpHeader = "HTTP/1.1 " + String(_statusCode);
			const char* statusMsg = getStatusMessage(_statusCode);
			const char* CRLFseparator = "\r\n";
			if(statusMsg) {
				httpHeader += " ";
				httpHeader += statusMsg;
			}
			httpHeader += CRLFseparator;

			log_d("Sending response with status code %d", _statusCode);
			this->_idf_send(httpHeader.c_str(), httpHeader.length());

			log_d("Response headers:");
			for(auto it : _headers) {
				const String &field = it.first;
				const String &value = it.second;
				if(field.isEmpty())
					continue;
				String headerLine = field + ": " + value + CRLFseparator;
				log_d("    %s", (field + ": " + value).c_str());
				this->_idf_send(headerLine.c_str(), headerLine.length());
			}

			this->_idf_send(CRLFseparator, strlen(CRLFseparator));

			_headersSent = true;

			if(buf && len > 0) {
				log_d("Sending response body of length %d", len);
				this->_idf_send(buf, len);
			}
		}
		catch(std::exception &e) {
			log_e("Sending response failed: %s", e.what());
		}

		// for(auto it : _headers) {
		// 	const String &field = it.first;
		// 	const String &value = it.second;
		// 	httpd_resp_set_hdr(req.req, field.c_str(), value.c_str());
		// }

		// httpd_resp_set_status(req.req, statusCodeStr.c_str());
		// // httpd_resp_set_type(req.req, contentType.c_str());

		// httpd_resp_send(req.req, (const char*)buf, len);
	}

  protected:

	void _idf_send(const void* buf, size_t len) {
		if(int status = httpd_send(req.req, (const char*)buf, len) < 0) {
			switch(status) {
				case HTTPD_SOCK_ERR_INVALID:
					throw std::runtime_error("Failed to send response: HTTPD_SOCK_ERR_INVALID");
				case HTTPD_SOCK_ERR_TIMEOUT:
					throw std::runtime_error("Failed to send response: HTTPD_SOCK_ERR_TIMEOUT");
				case HTTPD_SOCK_ERR_FAIL:
					throw std::runtime_error("Failed to send response: HTTPD_SOCK_ERR_FAIL");
				default:
					throw std::runtime_error("Failed to send response");
			}
		}
	}
};


} // namespace express
