#pragma once

#include "common.h"

#include "Route.h"

namespace express {

class RouteLayer : public Layer {

	Route route;
	
  public:
	RouteLayer(const String &path, Route &&route, bool caseSensitive = false, bool strict = false) :
	  Layer(path, caseSensitive, strict, true),
	  route(std::move(route)) {}

	void handleRequest(Request &req, Response &res, const NextFunction &next) override {
		express_log_d("Dispatching route layer at '%s'", path.c_str());
		route.dispatch(req, res, next);
	}

	void handleError(const String &error, Request &req, Response &res, const NextFunction &next) override {
		next(error);
	}

	// bool match(const String &pathname) override {
	// 	// return route.match(pathname);
	// 	return Layer::match(pathname);
	// }

	bool isRoute() const override {
		return true;
	}

	Route& getRoute() {
		return route;
	}
};

} // namespace express
