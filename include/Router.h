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
		auto layer = std::make_unique<RouteLayer>(path, Route());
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

	void handle(Request &req, Response &res, const NextFunction &callback) {
		log_v("Router handler called");

		auto protohost = _getProtohost(req.url);
		String removed;
		bool slashAdded = false;

		auto it = stack.begin();
		auto &stack = this->stack;

		auto parentUrl = req.baseUrl;

		httpd_method_t method = req.method;
		auto done = [&req, originalBaseUrl = req.baseUrl, &callback](const String &err = "") {
			// restore
			req.baseUrl = std::move(originalBaseUrl);
			//req.params
			callback(err);
		};

		//TODO: handle params
		//TODO: handle OPTIONS

		String layerError;

		bool match = false;
		bool shouldContinue = true;

		log_v("Router layers processing started (%d layers)", stack.size());

		while(shouldContinue && !match && it != stack.end()) {
			auto &layer = *it++;

			String path = req.path();
			if(path.isEmpty()) {
				log_v("Request path is empty, exiting router");
				return done(layerError);
			}

			// remove added slash
			if (slashAdded) {
				req.url = req.url.substring(1);
				slashAdded = false;
			}

			// restore altered req.url
			if (!removed.isEmpty()) {
				req.baseUrl = parentUrl;
				req.url = protohost + removed + req.url.substring(protohost.length());
				removed = "";
			}

			// try {
				// log_v("Matching layer #%d for path: %s", std::distance(stack.begin(), it) - 1, path.c_str());
				log_d("Matching layer at path '%s' for path '%s', end: %s", layer->getPath().c_str(), path.c_str(), layer->end ? "true" : "false");
				match = layer->match(path);
				log_v("Layer matched: %s", match ? "true" : "false");
			// }
			// catch(...) {
			// 	// layerError
			// 	continue;
			// }

			if(!match) {
				continue;
			}

			if(layer->isRoute()) {

				if(!layerError.isEmpty()) {
					// routes do not match with a pending error
					match = false;
					continue;
				}

				// build up automatic options response
				//for(auto &layer : stack) {
				// ...

				// auto &route = static_cast<RouteLayer &>(*layer).getRoute();

				// bool hasMethod = route._handlesMethod(method);

				// build up automatic options response
				// if(!hasMethod && method == HTTP_OPTIONS && methods) {
				// 	// methods.push.apply(methods, route._methods());
				// }

				// don't even bother matching route
				// if(!hasMethod && method != HTTP_HEAD) {
				// 	match = false;
				// }
			}

			NextFunction next = [&done, &shouldContinue, &match, &layerError](const String &err) {
				log_i("Router next() called");
				layerError = (err == "route" ? "" : err);
				// signal to exit router
				if(err == "router") {
					return done();
				}

				log_d("Continuing to next layer in router");
				shouldContinue = true;
				match = false;
			};

			shouldContinue = false;

			//TODO: process params

			if(layer->isRoute()) {
				layer->handleRequest(req, res, next);
			}
			else {
				auto &layerPath = layer->getPath();
				if(!layerPath.isEmpty() && layerPath != "/") {
					// Validate path is a prefix match
					if(layerPath != path.substring(0, layerPath.length())) {
						log_d("Layer path is not a prefix match, continuing");
						next(layerError);
						continue;
					}
					// Validate path breaks on a path separator
					auto c = path[layerPath.length()];
					if(c && c != '/') {
						log_d("Layer path does not break on a path separator, continuing");
						next(layerError);
						continue;
					}

					// Trim off the part of the url that matches the route
					// middleware (.use stuff) needs to have the path stripped
					// log_d("trim prefix (%s) from url %s", layerPath, req.url);
					removed = layerPath;
					req.url = protohost + req.url.substring(protohost.length() + removed.length());

					// Ensure leading slash
					if (!protohost && req.url[0] != '/') {
						req.url = '/' + req.url;
						slashAdded = true;
					}

					// Setup base URL (no trailing slash)
					req.baseUrl = parentUrl + (removed[removed.length() - 1] == '/'
						? removed.substring(0, removed.length() - 1)
						: removed);
				}


				if(!layerError.isEmpty()) {
					log_d("Handling error in middleware layer");
					layer->handleError(layerError, req, res, next);
				}
				else {
					log_d("Handling request in middleware layer");
					layer->handleRequest(req, res, next);
				}
			}
			log_d("Layer #%d processing finished, shouldContinue=%d, match=%d", std::distance(stack.begin(), it) - 1, shouldContinue, match);
		}

		// No match
		if(!match) {
			log_d("No matching layer found in router");
			return done(layerError);
		}

		log_d("Router handler finished");
	}

	/**
	 * Get get protocol + host for a URL.
	 *
	 * @param {string} url
	 * @private
	 */
	static String _getProtohost(const String &url) {
		if(url.isEmpty() || url[0] == '/') {
			return "";
		}

		auto searchIndex = url.indexOf('?');
		auto pathLength = searchIndex != -1
			? searchIndex
			: url.length();
		
		auto fqdnIndex = url.substring(0, pathLength).indexOf("://");

		return fqdnIndex != -1
			? url.substring(0, url.indexOf('/', 3 + fqdnIndex))
			: "";
	}
};

} // namespace express
