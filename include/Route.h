#pragma once

#include "common.h"
#include <vector>

#include "Request.h"
#include "HandlerLayer.h"

namespace express {

static inline const char* methodToString(httpd_method_t method) {
	switch(method) {
		case HTTP_GET: return "GET";
		case HTTP_POST: return "POST";
		case HTTP_PUT: return "PUT";
		case HTTP_DELETE: return "DELETE";
		case HTTP_PATCH: return "PATCH";
		case HTTP_OPTIONS: return "OPTIONS";
		case HTTP_HEAD: return "HEAD";
		case HTTP_CONNECT: return "CONNECT";
		case HTTP_TRACE: return "TRACE";
		case HTTP_ANY: return "ANY";
		default: return "UNKNOWN";
	}
}

class Route {

	// String path;
	// Store concrete handler layers by value (no polymorphism required here)
	std::vector<HandlerLayer> stack;
	bool _all = false;

  public:
	Route() {}

	// Sorry for this macro, but it is more manageable to define it like this ¯\_(ツ)_/¯
	#define HTTP_HANDLER(method, method_t)                                          \
		template <HandlerLike... H>                                                 \
		Route &method(H &&... handlers) {                                           \
			auto handlerArray = getHandlers(std::forward<H>(handlers)...);          \
			for(auto &handler : handlerArray) {                                     \
				stack.emplace_back(static_cast<httpd_method_t>(method_t), handler); \
			}                                                                       \
			return *this;                                                           \
		}

	HTTP_HANDLER(all, HTTP_ANY);
	HTTP_HANDLER(delete_, HTTP_DELETE);
	HTTP_HANDLER(get, HTTP_GET);
	HTTP_HANDLER(head, HTTP_HEAD);
	HTTP_HANDLER(post, HTTP_POST);
	HTTP_HANDLER(put, HTTP_PUT);
	HTTP_HANDLER(connect, HTTP_CONNECT);
	HTTP_HANDLER(options, HTTP_OPTIONS);
	HTTP_HANDLER(trace, HTTP_TRACE);
	HTTP_HANDLER(patch, HTTP_PATCH);

	#undef HTTP_HANDLER

	template <HandlerLike... H>
	Route &on(httpd_method_t method, H &&... handlers) {
		auto handlerArray = getHandlers(std::forward<H>(handlers)...);
		for(auto &handler : handlerArray) {
			stack.emplace_back(method, handler);
		}
		return *this;
	}

	//implemented in Layer
	// bool match(const String &pathname) {
	// 	//TODO: implement path matching
	// 	return pathname == path;
	// }

	void dispatch(Request &req, Response &res, const NextFunction &done) {
		express_log_v("Route dispatch called");

		auto it = stack.begin();
		auto &stack = this->stack;
		httpd_method_t method = req.method;

		if(stack.size() == 0) {
			express_log_d("No layers in route");
			return done();
		}

		if(method == HTTP_HEAD && !this->_handlesMethod(HTTP_HEAD)) {
			method = HTTP_GET;
		}

		String layerError;

		bool match = false;
		bool shouldContinue = true;

		while(shouldContinue && it != stack.end()) {
			auto &layer = *it++;
			match = layer.matchMethod(method);
			if(!match) {
				continue;
			}

			NextFunction next = [&done, &shouldContinue, &layerError](const String &err) {
				express_log_d("Route next() called");
				layerError = err;

				// signal to exit route
				if(err == "route") {
					return done();
				}

				// signal to exit router
				if(err == "router") {
					return done(err);
				}

				shouldContinue = true;
			};

			shouldContinue = false;

			if(!layerError.isEmpty()) {
				express_log_d("Handling error in route layer");
				layer.handleError(layerError, req, res, next);
			}
			else {
				express_log_d("Handling %s request in route layer", methodToString(method));
				layer.handleRequest(req, res, next);
			}
		}

		// No match
		if(!match) {
			express_log_d("No matching layer found in route");
			return done(layerError);
		}

		express_log_d("Route dispatch finished");
	}

	bool _handlesMethod(httpd_method_t method) const {
		if(_all) {
			return true;
		}
		for(const auto &layer : stack) {
			if(layer.getMethod() == method) {
				return true;
			}
		}
		return false;
	}
};

} // namespace express