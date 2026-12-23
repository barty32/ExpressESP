#pragma once

#include "common.h"

#include <any>

namespace express {

class RequestBodyStream : public Stream {

	Request &request;

	int bytesRead = 0;

  public:

	RequestBodyStream(Request &req) :
	  request(req) {}

	int available() override;
	int read() override;
	int peek() override;

	size_t readBytes(char *buffer, size_t length) override;

	size_t write(uint8_t) override {
		express_log_e("RequestBodyStream: write not supported!");
		assert(false);
		return 0;
	}
};

class Request {

	friend class Response;
	friend class RequestBodyStream;
	friend class EventSource;

	httpd_req_t* req;
	Socket _socket;

  public:

	Application* app = nullptr;
	const httpd_method_t method;

	Request(httpd_req_t* r) :
	  req(r),
	  _socket(r->handle, httpd_req_to_sockfd(r)),
	  method(static_cast<httpd_method_t>(req->method)) {}

	virtual ~Request() = default;

	Socket getSocket() const {
		return _socket;
	}

	String get(const String &name) const {
		return this->header(name);
	}

	String header(const String &name) const {
		String lc = name;
		lc.toLowerCase();
		//TODO: handle referer vs referrer
		return this->_getHeader(lc.c_str());
	}

	RequestBodyStream body() {
		return RequestBodyStream(*this);
	}

	std::vector<String> accepts() const {
		// return this->_getHeader("Accept");
		//TODO
		return std::vector<String>(); 
	}

	String accepts(const String &type) const {
		// String acceptHeader = this->accepts();
		// TODO: improve
		// if(acceptHeader.indexOf(type) >= 0) {
		// 	return type;
		// }
		return "";
	}

	template <typename Container>
	String accepts(const Container &types) const {
		for(auto it : types) {
			//TODO
		}
		return "";
	}

	// acceptsCharsets();
	// acceptsEncodings();
	// acceptsLanguages();

	// range();

	// accepted;

	String is(const String &type) const {
		//TODO
		return "";
	}

	template <typename Container>
	String is(const Container &types) const {
		for(auto it : types) {
			//TODO
		}
		return "";
	}

	String protocol() const {
		//TODO, handle X-Forwarded-Proto
		return this->secure() ? "https" : "http";
	}

	/** @return `true` if the request came over TLS. */
	bool secure() const {
		// Only the HTTPS server has a transport context (the TLS configuration)
		return httpd_get_global_transport_ctx(req->handle) != nullptr;
	}

	String host() const {
		//TODO: X-Forwarded-Host
		return this->_getHeader("Host");
	}

	String hostname() const {
		//TODO: check if correct
		String h = this->host();
		int index = h.indexOf(':');
		if(index > 0) {
			return h.substring(0, index);
		}
		return h;
	}

	IPAddress ip() const {
		IPAddress addr;
		String ipRaw = this->_getHeader("X-Forwarded-For");
		//TODO: this is certainly not correct, the header may contain multiple IPs
		addr.fromString(ipRaw);
		return addr;
	}

	std::vector<IPAddress> ips() const {
		std::vector<IPAddress> result;
		String ipsRaw = this->_getHeader("X-Forwarded-For");
		//TODO...
		return result;
	}

	std::vector<String> subdomains() const {
		std::vector<String> result;
		String host = this->host();
		//TODO...
		return result;
	}

	// const bool fresh;
	// const bool stale;

	// body;
	// std::map<String, String> cookies;

	// String method() const {
	// 	switch(req->method) {
	// 		case HTTP_GET:
	// 			return "GET";
	// 		case HTTP_POST:
	// 			return "POST";
	// 		case HTTP_PUT:
	// 			return "PUT";
	// 		case HTTP_DELETE:
	// 			return "DELETE";
	// 		case HTTP_PATCH:
	// 			return "PATCH";
	// 		case HTTP_HEAD:
	// 			return "HEAD";
	// 		case HTTP_OPTIONS:
	// 			return "OPTIONS";
	// 		default:
	// 			return "UNKNOWN";
	// 	}
	// }



	// params;

	//TODO: std::map<String, String>
	String query() {
		return this->_getQuery();
	}
	
	// route;
	// signedCookies;

	// String originalUrl() const {
	// 	return String(req->uri);
	// }

	String url = String(req->uri);
	String originalUrl = url;
	String baseUrl;

	// String url() const {
	// 	return req->uri;
	// }

	// String baseUrl() const {
	// 	return ""; //TODO
	// }

	String path() const {
		//TODO
		auto &str = originalUrl;
		int q = str.indexOf('?');
		int h = str.indexOf('#');
		if(h >= 0 && (q < 0 || h < q)) {
			return str.substring(0, h);
		}
		if(q >= 0) {
			return str.substring(0, q);
		}
		return str;
	}

	// app;
	// res;
	// next();

	size_t payloadLength() const {
		return req->content_len;
	}

	size_t readPayload(char* buf, size_t len) const {
		return httpd_req_recv(req, buf, len);
	}

  protected:

	String _getHeader(const char* name) const {
		size_t len = httpd_req_get_hdr_value_len(req, name);
		if(len > 0) {
			char buf[len + 1];
			if(httpd_req_get_hdr_value_str(req, name, buf, len + 1) == ESP_OK) {
				return buf;
			}
		}
		return "";
	}

	String _getQuery() const {
		size_t len = httpd_req_get_url_query_len(req);
		if(len > 0) {
			char buf[len + 1];
			if(httpd_req_get_url_query_str(req, buf, len + 1) == ESP_OK) {
				return buf;
			}
		}
		return "";
	}
};

#ifdef EXPRESS_USE_ARDUINOJSON

class JsonRequest : public Request {
  public:
	// JsonDocument body;

	JsonDocument body() {
		// return std::any_cast<JsonDocument&>(Request::body);
		JsonDocument doc;
		if(this->get("Content-Type").indexOf("application/json") < 0) {
			return doc;
		}
		express_log_d("Parsing json body");
		size_t len = this->payloadLength() + 1;
		char* buf = new char[len];
		if(!buf) {
			throw std::length_error("Failed to allocate buffer for JSON body");
			// res.sendStatus(413);
			// return doc;
		}
		this->readPayload(buf, len);
		buf[len - 1] = '\0';
		deserializeJson(doc, buf, len);
		delete[] buf;
		return doc;
	}
};

#endif

} // namespace express
