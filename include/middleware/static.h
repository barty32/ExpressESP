#pragma once

#include "../common.h"

#include "../Request.h"
#include "../Response.h"

namespace express {

struct ServeStaticOptions {
	bool fallthrough = true;
	bool redirect = true; // Redirect to trailing "/" when the pathname is a dir.
};

static inline RequestHandler serveStatic(FS &fs, String root, ServeStaticOptions options = ServeStaticOptions{}) {
	if(!root.endsWith("/")) {
		root += "/";
	}
	return [options = std::move(options), &fs, root = std::move(root)](Request &req, Response &res, const NextFunction &next) {
		if(req.method != HTTP_GET && req.method != HTTP_HEAD) {
			if(options.fallthrough) {
				next();
				return;
			}

			// method not allowed
			res.header("Allow", "GET, HEAD");
			res.header("Content-Length", "0");
			res.status(405).end();
			return;
		}

		//TODO: implement properly

		if(fs.exists(root + req.path())) {
			res.sendFile(fs.open(root + req.path(), "r"));
			return;
		}

		//try gzip
		if(fs.exists(root + req.path() + ".gz")) {
			res.header("Content-Encoding", "gzip");
			res.sendFile(fs.open(root + req.path() + ".gz", "r"));
			return;
		}

		next();
	};
}

} // namespace express
