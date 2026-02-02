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

	// template <typename... HandlerT>
	// ReturnSelf<HandlerT...> get(HandlerT... handlers) {
	// 	this->all([](Request &req, Response &res, NextFunction next) {
	// 		//blabla
	// 		next(); }, [](Request &req, Response &res, NextFunction next) {
	// 		//blabla
	// 	});
	// 	return *this;
	// }

	// template <typename... HandlerT>
	// ReturnSelf<HandlerT...> post(HandlerT... handlers);

	// template <typename... T>
	// ReturnSelf<T...> put(T... handlers);

	// template <typename... T>
	// ReturnSelf<T...> Delete(T... handlers);

	// template <typename... T>
	// ReturnSelf<T...> patch(T... handlers);

	// template <typename... T>
	// ReturnSelf<T...> options(T... handlers);

	// template <typename... T>
	// ReturnSelf<T...> head(T... handlers);

	void dispatch(Request &req, Response &res, NextFunction done) {

		auto it = stack.begin();
		auto &stack = this->stack;
		httpd_method_t method = req.method;

		if(method == HTTP_HEAD && !this->_handlesMethod(HTTP_HEAD)) {
			method = HTTP_GET;
		}

		NextFunction next = [&req, &res, &done, &it, &stack, &next, method](const String &err) {
			// signal to exit route
			if(err == "route") {
				return done();
			}

			// signal to exit router
			if(err == "router") {
				return done(err);
			}

			// no more matching layers
			if(it == stack.end()) {
				return done(err);
			}

			bool match = false;

			while(!match && it != stack.end()) {
				auto &layer = *it;
				match = layer.getMethod() == method;
				++it;
			}

			// No match
			if(!match) {
				return done(err);
			}

			auto &layer = *it;
			if(!err.isEmpty()) {
				layer.handleError(err, req, res, next);
			}
			else {
				layer.handleRequest(req, res, next);
			}
		};
		//bootstrap
		next();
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