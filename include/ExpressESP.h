#pragma once

#include "common.h"

#include "Request.h"
#include "Response.h"
#include "Router.h"
#include "Server.h"

#include "middleware/cors.h"
#include "middleware/static.h"

#include "EventSource.h"
#include "URLSearchParams.h"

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
		express_log_d("Application handler called");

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


// static inline RequestHandler json() {
// 	return [](Request &req, Response &res, const NextFunction &next) {
// 		if(req.get("Content-Type").indexOf("application/json") < 0) {
// 			return next();
// 		}
// 		#ifdef EXPRESS_USE_ARDUINOJSON
// 			express_log_d("Executing json middleware");
// 			size_t len = req.payloadLength() + 1;
// 			char* buf = new char[len];
// 			if(!buf) {
// 				res.sendStatus(413);
// 				return;
// 			}
// 			req.readPayload(buf, len);
// 			buf[len - 1] = '\0';

// 			JsonDocument doc;
// 			deserializeJson(doc, buf, len);
// 			req.body = std::move(doc);
// 			delete[] buf;
// 		#endif
// 		next();
// 	};
// }


// class JsonRequest : public Request {
//   public:
// 	// json body

// 	int body() {

// 	}
// };


struct HTTP {
	static Server &createServer(int options, RequestHandler requestListener) {
		express_log_d("Creating Server instance");
		Server* s = new Server(requestListener);
		return *s;
	}

	static Server &createServer(int options, Application &app) {
		return HTTP::createServer(options, [&app](Request &req, Response &res, const NextFunction &next) {
			express_log_d("Calling app handler from server");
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
};

struct HTTPS {
	static SecureServer &createServer(int options, RequestHandler requestListener) {
		express_log_d("Creating Server instance");
		SecureServer* s = new SecureServer(requestListener);
		return *s;
	}

	static SecureServer &createServer(int options, Application &app) {
		return HTTPS::createServer(options, [&app](Request &req, Response &res, const NextFunction &next) {
			express_log_d("Calling app handler from server");
			app.handle(req, res, next);
		});
	}

	static SecureServer &createServer(RequestHandler requestListener) {
		return HTTPS::createServer(0, requestListener);
	}

	static SecureServer &createServer(Application &app) {
		return HTTPS::createServer(0, app);
	}

	//after calling this function the server reference is no longer valid
	static void deleteServer(SecureServer &server) {
		delete &server;
	}
};

}// namespace espserver

