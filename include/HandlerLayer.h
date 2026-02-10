#pragma once

#include "common.h"

namespace express {

class HandlerLayer : public Layer {

	RequestHandler handler;
	httpd_method_t method = static_cast<httpd_method_t>(HTTP_ANY);

  public:
	HandlerLayer(httpd_method_t method, RequestHandler h) :
	  Layer("/"),
	  method(method),
	  handler(h) {}

	void handleRequest(Request &req, Response &res, const NextFunction &next) override {
		handler(req, res, next);
	}

	void handleError(const String &error, Request &req, Response &res, const NextFunction &next) override {
		handler(req, res, next);
	}

	httpd_method_t getMethod() const {
		return method;
	}

	bool matchMethod(httpd_method_t method) const {
		return this->method == static_cast<httpd_method_t>(HTTP_ANY) || this->method == method;
	}
};

} // namespace express
