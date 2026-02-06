#pragma once

#include "common.h"

namespace express {

class MiddlewareLayer : public Layer {

	RequestHandler handler;

  public:
	MiddlewareLayer(const String &path, RequestHandler h) :
	  Layer(path),
	  handler(h) {}

	void handleRequest(Request &req, Response &res, const NextFunction &next) override {
		handler(req, res, next);
	}

	void handleError(const String &error, Request &req, Response &res, const NextFunction &next) override {
		handler(req, res, next);
	}
};

} // namespace express
