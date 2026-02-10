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

	template <HandlerLike... H>
	Route &all(H &&... handlers) {
		auto handlerArray = getHandlers(std::forward<H>(handlers)...);
		for(auto &handler : handlerArray) {
			stack.emplace_back(static_cast<httpd_method_t>(HTTP_ANY), handler);
		}
		_all = true;
		return *this;
	}

	template <HandlerLike... H>
	Route &get(H &&... handlers) {
		auto handlerArray = getHandlers(std::forward<H>(handlers)...);
		for(auto &handler : handlerArray) {
			stack.emplace_back(HTTP_GET, handler);
		}
		return *this;
	}

	template <HandlerLike... H>
	Route &post(H &&... handlers) {
		auto handlerArray = getHandlers(std::forward<H>(handlers)...);
		for(auto &handler : handlerArray) {
			stack.emplace_back(HTTP_POST, handler);
		}
		return *this;
	}

	//TODO:
	//put
	//delete
	//patch
	//options
	//head

	//implemented in Layer
	// bool match(const String &pathname) {
	// 	//TODO: implement path matching
	// 	return pathname == path;
	// }

	void dispatch(Request &req, Response &res, const NextFunction &done) {
		log_v("Route dispatch called");

		auto it = stack.begin();
		auto &stack = this->stack;
		httpd_method_t method = req.method;

		if(stack.size() == 0) {
			log_d("No layers in route");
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
				log_d("Route next() called");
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
				log_d("Handling error in route layer");
				layer.handleError(layerError, req, res, next);
			}
			else {
				log_d("Handling %s request in route layer", methodToString(method));
				layer.handleRequest(req, res, next);
			}
		}

		// No match
		if(!match) {
			log_d("No matching layer found in route");
			return done(layerError);
		}

		log_d("Route dispatch finished");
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