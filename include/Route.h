#pragma once

#include "common.h"
#include <vector>

#include "Request.h"
#include "HandlerLayer.h"

namespace express {

class Route {

	String path;
	// Store concrete handler layers by value (no polymorphism required here)
	std::vector<HandlerLayer> stack;

  public:
	Route(const String &path) :
	  path(path) {}

	// template <typename... H>
	// using ReturnSelf = std::enable_if_t<(std::is_convertible_v<H, RequestHandler> && ...), Route &>;

	// // std::enable_if_t<(std::is_convertible_v<T, RequestHandler> && ...), Route &> all(T... handlers) {
	// template <typename... HandlerT>
	// ReturnSelf<HandlerT...> all(HandlerT... handlers) {
	// 	// handlers
	// 	// static_assert((std::is_convertible_v<T, RequestHandler> && ...), "aaa");
	// 	std::array<RequestHandler, sizeof...(handlers)> handlerArray = {handlers...};
	// 	for(auto &handler : handlerArray) {
	// 		Layer layer;
	// 		// layer.handle = handler;
	// 		stack.push_back(layer);
	// 	}
	// 	return *this;
	// }

	template <HandlerLike... H>
	Route &all(H &&... handlers) {
		auto handlerArray = getHandlers(std::forward<H>(handlers)...);
		for(auto &handler : handlerArray) {
			stack.emplace_back(HTTP_ANY, handler);
		}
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

	bool match(const String &pathname) {
		//TODO: implement path matching
		return pathname == path;
	}

	void dispatch(Request &req, Response &res, const NextFunction &done) {
		log_d("Route dispatch called");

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
			match = layer.getMethod() == method;

			if(!match) {
				continue;
			}

			NextFunction next = [&done, &shouldContinue, &match, &layerError](const String &err) {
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
				log_d("Handling request in route layer");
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
		for(const auto &layer : stack) {
			if(layer.getMethod() == method) {
				return true;
			}
		}
		return false;
	}
};

} // namespace express