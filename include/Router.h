#pragma once

#include "common.h"
#include <list>

#include "MiddlewareLayer.h"
#include "RouteLayer.h"
#include "Request.h"

namespace express {

class Router {

	bool caseSensitive = false;
	bool strict = false;

	//params

	std::list<std::unique_ptr<Layer>> stack;

  public:

	// template <typename... H>
	// using ReturnSelf = std::enable_if_t<(std::is_convertible_v<H, RequestHandler> && ...), Router &>;

	// Accept path + variadic handlers (each either 2-arg or 3-arg; Req/Res may be derived)
	template <HandlerLike... H>
	Router &all(const String &path, H &&... handlers) {
		// auto handlerArray = getHandlers(std::forward<H>(handlers)...);
		// for(auto &handler : handlerArray) {
		// 	// RouteLayer layer(path, Route().all(handler));
		// 	// stack.emplace_back(layer);
		// }
		this->route(path).all(std::forward<H>(handlers)...);
		return *this;
	}

	// Path-less version defaults to "/"
	template <HandlerLike... H>
	Router &all(H &&... handlers) {
		return this->all("/", std::forward<H>(handlers)...);
	}

	// void test() {


	// 	this->all([](Request &req, Response &res, NextFunction next) {
	// 		// example 3-arg handler
	// 			next();
	// 		},
	// 			[](JsonRequest &req, Response &res) {
	// 			// example 2-arg handler with derived request
	// 		},
	// 				[](Request &req, Response &res) {
	// 			// example 2-arg handler
	// 		});
	// }

	// template <typename... HandlerT>
	// ReturnSelf<HandlerT...> get(const String &path, HandlerT... handlers) {
	// 	std::array<RequestHandler, sizeof...(handlers)> handlerArray = {handlers...};
	// 	for(auto &handler : handlerArray) {
	// 		stack.push_back(handler);
	// 	}
	// 	return *this;
	// }

	template <HandlerLike... H>
	Router &get(const String &path, H &&... handlers) {
		this->route(path).get(std::forward<H>(handlers)...);
		return *this;
	}

	template <HandlerLike... H>
	Router &get(H &&... handlers) {
		return this->get("/", std::forward<H>(handlers)...);
	}

	template <HandlerLike... H>
	Router &post(const String &path, H &&... handlers) {
		this->route(path).post(std::forward<H>(handlers)...);
		return *this;
	}

	template <HandlerLike... H>
	Router &post(H &&... handlers) {
		return this->post("/", std::forward<H>(handlers)...);
	}

	// Router &post(const String &path, RequestHandler handlers...);
	// Router &put(const String &path, RequestHandler handlers...);
	// Router &Delete(const String &path, RequestHandler handlers...);
	// Router &patch(const String &path, RequestHandler handlers...);
	// Router &options(const String &path, RequestHandler handlers...);
	// Router &head(const String &path, RequestHandler handlers...);

	// Router &param(const String &name, RequestParamHandler handler);

	Route &route(const String &path) {
		log_d("Creating route for path: %s", path.c_str());
		auto layer = std::make_unique<RouteLayer>(path, Route(path));
		if(!layer) {
			throw std::bad_alloc();
		}
		auto &route = layer->getRoute();
		stack.emplace_back(std::move(layer));
		return route;
	}

	// template <typename... HandlerT>
	// ReturnSelf<HandlerT...> use(HandlerT... handlers) {
	// 	this->use("/", handlers...);
	// 	return *this;
	// }

	// template <typename... HandlerT>
	// ReturnSelf<HandlerT...> use(const String &path, HandlerT... handlers) {
	// 	std::array<RequestHandler, sizeof...(handlers)> handlerArray = {handlers...};
	// 	for(auto &handler : handlerArray) {
	// 		stack.push_back(MiddlewareLayer(path, handler));
	// 	}
	// 	return *this;
	// }

	template <HandlerLike... H>
	Router &use(const String &path, H &&... handlers) {
		auto handlerArray = getHandlers(std::forward<H>(handlers)...);
		for(auto &handler : handlerArray) {
			auto layer = std::make_unique<MiddlewareLayer>(path, handler);
			stack.emplace_back(std::move(layer));
		}
		return *this;
	}

	// Path-less version defaults to "/"
	template <HandlerLike... H>
	Router &use(H &&... handlers) {
		return this->use("/", std::forward<H>(handlers)...);
	}

	void handle(Request &req, Response &res, NextFunction callback) {
		log_i("Router handler called");
		auto it = stack.begin();
		auto &stack = this->stack;
		httpd_method_t method = req.method;
		NextFunction done = callback;

		//TODO: handle params
		//TODO: handle OPTIONS

		NextFunction next = [&req, &res, &done, &it, &stack, &next, method](const String &err) {
			log_i("Router next() called - starting processing");
			String layerError = err;
			if(err == "route") {
				layerError = "";
			}

			// signal to exit router
			if(err == "router") {
				return done();
			}

			// no more matching layers
			if(it == stack.end()) {
				return done(layerError);
			}

			String path = ""; //getPathname(req);
			// if(path.isEmpty()) {
			// 	return done(layerError);
			// }

			bool match = false;

			while(!match && it != stack.end()) {
				auto &layer = *it;
				try{
					match = layer->match(path);
				}
				catch(...) {
					// layerError
				}
				++it;

				if(!match) {
					continue;
				}

				if(!layer->isRoute()) {
					// process non-route handlers normally
					continue;
				}

				auto &route = static_cast<RouteLayer&>(*layer).getRoute();

				if (layerError) {
					// routes do not match with a pending error
					match = false;
					continue;
				}

				bool hasMethod = route._handlesMethod(method);

				// build up automatic options response
				// if(!hasMethod && method == HTTP_OPTIONS && methods) {
				// 	// methods.push.apply(methods, route._methods());
				// }

				// don't even bother matching route
				if(!hasMethod && method != HTTP_HEAD) {
					match = false;
				}
			}

			// No match
			if(!match) {
				return done(layerError);
			}

			auto &layer = *it;
			if(!err.isEmpty()) {
				next(layerError.isEmpty() ? err : layerError);
			}
			else if(layer->isRoute()) {
				layer->handleRequest(req, res, next);
			}
			else {
				//TODO: trim prefix
				if(layerError) {
					layer->handleError(layerError, req, res, next);
				}
				else {
					layer->handleRequest(req, res, next);
				}
			}
		};
		//bootstrap
		log_i("Router::handle calling next()");
		next();
	}
	
};

} // namespace express
