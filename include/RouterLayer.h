#pragma once

#include "common.h"

#include "Router.h"

namespace express {

class RouterLayer : public Layer {

	Router router;

  public:
	RouterLayer(const String &path, Router &&router, bool caseSensitive = false) :
	  Layer(path, caseSensitive, false, false),
	  router(std::move(router)) {}

	void handleRequest(Request &req, Response &res, const NextFunction &next) override {
		router.handle(req, res, next);
	}

	void handleError(const String &error, Request &req, Response &res, const NextFunction &next) override {
	}

	bool match(const String &pathname) override {
		return true;
	}
};

} // namespace express
