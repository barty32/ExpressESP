#pragma once

#include "common.h"

namespace express {

class MiddlewareLayer : public Layer {

	RequestHandler handler;

  public:
	MiddlewareLayer(const String &path, RequestHandler h, bool caseSensitive = false) :
	  Layer(path, caseSensitive, false, false),
	  handler(h) {}

	void handleRequest(Request &req, Response &res, const NextFunction &next) override {
		express_log_d("Handling middleware layer at '%s'", path.c_str());
		handler(req, res, next);
	}

	void handleError(const String &error, Request &req, Response &res, const NextFunction &next) override {
		handler(req, res, next);
	}
};

} // namespace express
