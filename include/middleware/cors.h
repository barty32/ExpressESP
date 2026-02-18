#pragma once

#include "../common.h"

#include "../Request.h"
#include "../Response.h"

namespace express {

struct CorsOptions {
	String origin = "*"; // reflect request origin, or set to a specific origin
	String methods = "GET,HEAD,PUT,PATCH,POST,DELETE";
	bool allowedHeaders = true; // reflect request headers, or set to specific headers (e.g. "Content-Type")
	// bool exposedHeaders = false; // set Access-Control-Expose-Headers to specific headers (e.g. "Content-Length")
	bool credentials = false; // set Access-Control-Allow-Credentials
	// int maxAge = 0;           // set Access-Control-Max-Age to specific value (in seconds)
	bool preflightContinue = false; // pass the CORS preflight response to the next handler
	int optionsSuccessStatus = 204; // some legacy browsers (e.g. IE11) choke on 204
};

static void configureOrigin(Response &res, const CorsOptions &options) {
	if(options.origin.isEmpty() || options.origin == "*") {
		res.header("Access-Control-Allow-Origin", "*");
	}
	else {
		res.header("Access-Control-Allow-Origin", options.origin);
	}
}

static void configureMethods(Response &res, const CorsOptions &options) {
	res.header("Access-Control-Allow-Methods", options.methods);
}

static void configureAllowedHeaders(Response &res, const CorsOptions &options) {
	if(options.allowedHeaders) {
		res.header("Access-Control-Allow-Headers", "*");
	}
}

// static void configureMaxAge(Response &res, const CorsOptions &options) {
// 	if(options.maxAge > 0) {
// 		res.header("Access-Control-Max-Age", options.maxAge);
// 	}
// }

// static void configureExposedHeaders(Response &res, const CorsOptions &options) {
// 	if(options.exposedHeaders) {
// 		res.header("Access-Control-Expose-Headers", options.exposedHeaders);
// 	}
// }

static void configureCredentials(Response &res, const CorsOptions &options) {
	if(options.credentials) {
		res.header("Access-Control-Allow-Credentials", "true");
	}
}

static inline RequestHandler cors(CorsOptions options = CorsOptions{}) {
	return [options = std::move(options)](Request &req, Response &res, const NextFunction &next) {
		if(req.method == HTTP_OPTIONS) {

			configureOrigin(res, options);
			configureCredentials(res, options);
			configureMethods(res, options);
			configureAllowedHeaders(res, options);
			// configureMaxAge(res, options);
			// configureExposedHeaders(res, options);

			if(options.preflightContinue) {
				next();
			}
			else {
				// Safari (and potentially other browsers) need content-length 0,
				//   for 204 or they just hang waiting for a body
				res.header("Content-Length", "0");
				res.status(options.optionsSuccessStatus);
				res.end();
			}
		}
		else {
			configureOrigin(res, options);
			configureCredentials(res, options);
			// configureExposedHeaders(res, options);
			next();
		}
	};
}

} // namespace express
