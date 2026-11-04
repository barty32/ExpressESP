#pragma once

#define EXPRESS_USE_ARDUINOJSON 1

#include <Arduino.h>
#include <FS.h>
#include <esp_https_server.h>
#include <lwip/sockets.h>

#ifdef EXPRESS_USE_ARDUINOJSON
	#include <ArduinoJson.h>
#endif

#include <concepts>
#include <array>
#include <any>
#include <functional>
#include <type_traits>
#include <tuple>

#include "StringUtils.h"

static const char* TAG = "express";
// #define express_log_v(format, ...) ESP_LOGV(TAG, ##__VA_ARGS__)
// #define express_log_d(format, ...) ESP_LOGD(TAG, ##__VA_ARGS__)
// #define express_log_i(format, ...) ESP_LOGI(TAG, ##__VA_ARGS__)
// #define express_log_w(format, ...) ESP_LOGW(TAG, ##__VA_ARGS__)
// #define express_log_e(format, ...) ESP_LOGE(TAG, ##__VA_ARGS__)

#define log_none(format, ...) do {} while (0)

#define express_log_v log_none
#define express_log_d log_none
#define express_log_i log_i
#define express_log_w log_w
#define express_log_e log_e

namespace express {

class Server;
class SecureServer;

class Request;
class Response;
class Router;
class Route;
class Layer;
class Application;

class URLSearchParams;

// using NextFunction = std::function<void(const String &error)>;
class NextFunction {
  private:

	using HandlerType = std::function<void(const String &)>;
	
	HandlerType handler;

  public:
	NextFunction(HandlerType h) :
	  handler(h) {
		// express_log_d("NextFunction copy constructor called");
	} //std::move(h)

	// NextFunction(std::function<void(const String &)> &h) :
	//   handler(h) {}

	// Templated constructor to allow passing lambdas directly (avoids lambda -> std::function -> NextFunction double user-defined conversion issue)
	template <typename F>
	requires requires(F f, const String &s) { f(s); }
	NextFunction(F &&f) : handler([fn = std::forward<F>(f)](const String &err) { fn(err); }) {
		// express_log_d("NextFunction templated constructor called");
	}

	// Default constructor creates a no-op handler
	NextFunction() : handler([](const String &){}) {
		// express_log_d("NextFunction default constructor called");
	}

	// Call with no arguments = success
	void operator()() const {
		// express_log_d("NextFunction called with no arguments");
		handler("");
	}

	// Call with error message
	void operator()(const String &error) const {
		// express_log_d("NextFunction called with error: %s", error.c_str());
		handler(error);
	}
};

template <typename req_t = Request>
concept RequestC = std::derived_from<req_t, Request>;

template <typename res_t = Response>
concept ResponseC = std::derived_from<res_t, Response>;

// template <typename Req = Request, typename Res = Response>
// using RequestHandlerT = std::function<void(Req &req, Res &res, NextFunction next)>;
// using RequestHandler = RequestHandlerT<>;

// template <RequestC req_t = Request, ResponseC res_t = Response>
// using RequestHandlerT = std::function<void(req_t &req, res_t &res, NextFunction next)>;
// using RequestHandler = RequestHandlerT<>;

// // Concepts for handler types
// template <typename fn_t = RequestHandler, typename req_t = Request, typename res_t = Response>
// concept HandlerWithNextC = requires(fn_t t, req_t &req, res_t &res, NextFunction next) {
// 	{ t(req, res, next) } -> std::same_as<void>;
// };

// template <typename fn_t = RequestHandler, typename req_t = Request, typename res_t = Response>
// concept HandlerWithoutNextC = requires(fn_t t, req_t &req, res_t &res) {
// 	{ t(req, res) } -> std::same_as<void>;
// };

// template <typename fn_t = RequestHandler, typename req_t, typename res_t>
// concept RequestHandlerC = RequestC<req_t> && ResponseC<res_t> && (HandlerWithNextC<fn_t, req_t, res_t> || HandlerWithoutNextC<fn_t, req_t, res_t>);

using RequestHandler = std::function<void(Request &req, Response &res, const NextFunction &next)>;
// typedef RequestHandlerT auto RequestHandler;

template <RequestC req_t = Request, ResponseC res_t = Response>
using RequestParamHandler = std::function<void(req_t &req, res_t &res, const NextFunction &next, const String &value, const String &name)>;
// ============================================================================================================================
//  Here is some magic template trickery to accept handlers with omitted NextFunction and allow derived Request/Response types
//  I have no idea what is going on there :D
// ============================================================================================================================

// Handler trait machinery to accept 2-arg (Req&, Res&) and 3-arg (Req&, Res&, NextFunction)
// with Req/Res derived from Request/Response. Lambdas convert to std::function automatically.

// Primary template: not a handler
template <typename T>
struct is_handler : std::false_type {};

// 2-arg handler specialization
template <typename Req, typename Res>
struct is_handler<std::function<void(Req &, Res &)>> : std::bool_constant<std::is_base_of_v<Request, Req> && std::is_base_of_v<Response, Res>> {};

// 3-arg handler specialization
template <typename Req, typename Res>
struct is_handler<std::function<void(Req &, Res &, const NextFunction &)>> : std::bool_constant<true/*std::is_base_of_v<Request, Req> && std::is_base_of_v<Response, Res>*/> {};

// Lambda/function traits to extract parameter list (only define for operator() pointers)
template <typename F>
struct function_traits; // primary (unused directly)

// const-qualified operator()
template <typename C, typename R, typename... Args>
struct function_traits<R (C::*)(Args...) const> {
	using return_type = R;
	using args_tuple = std::tuple<Args...>;
	static constexpr std::size_t arity = sizeof...(Args);
};

// non-const operator()
template <typename C, typename R, typename... Args>
struct function_traits<R (C::*)(Args...)> {
	using return_type = R;
	using args_tuple = std::tuple<Args...>;
	static constexpr std::size_t arity = sizeof...(Args);
};

template <typename H>
// concept LambdaHandler = (!is_handler<std::decay_t<H>>::value) && requires { &H::operator(); } && []() {
// 	using ptr_t = decltype(&H::operator());
// 	using traits = function_traits<ptr_t>;
// 	if constexpr(!(traits::arity == 2 || traits::arity == 3)) return false;
// 	if constexpr(!std::is_same_v<typename traits::return_type, void>) return false;
// 	if constexpr(!std::is_base_of_v<Request, std::remove_reference_t<std::tuple_element_t<0, typename traits::args_tuple>>>) return false;
// 	if constexpr(!std::is_base_of_v<Response, std::remove_reference_t<std::tuple_element_t<1, typename traits::args_tuple>>>) return false;
// 	if constexpr(traits::arity == 3) {
// 		if constexpr(!std::is_same_v<std::remove_reference_t<std::tuple_element_t<2, typename traits::args_tuple>>, const NextFunction>) return false;
// 	}
// 	return true;
// }();
concept LambdaHandler = requires { &H::operator(); };
// concept LambdaHandler = requires { &std::remove_reference_t<H>::operator(); };

template <typename T>
concept HandlerLike = is_handler<std::decay_t<T>>::value || LambdaHandler<T> || std::is_convertible_v<std::decay_t<T>, RequestHandler>;
//TODO: handle function pointers

// Adapt 2-arg handler to unified RequestHandler signature (adds implicit next())
// template <typename Req, typename Res>
// static inline auto adaptHandler(const std::function<void(Req &, Res &)> &h) {
// 	return [h](Request &baseReq, Response &baseRes, const NextFunction &next) {
// 		h(static_cast<Req &>(baseReq), static_cast<Res &>(baseRes));
// 	};
// }

// // Adapt 3-arg handler directly
// template <typename Req, typename Res>
// static inline auto adaptHandler(const std::function<void(Req &, Res &, const NextFunction &)> &h) {
// 	return [h](Request &baseReq, Response &baseRes, const NextFunction &next) {
// 		h(static_cast<Req &>(baseReq), static_cast<Res &>(baseRes), next);
// 	};
// }

// Generic wrapper: deduce and forward lambda or std::function
// Overload for std::function handlers (already covered by is_handler and adaptHandler)
// template <typename H>
// requires(is_handler<std::decay_t<H>>::value)
// static inline auto wrapHandler(H &&handler) {
// 	return adaptHandler(handler); // conversion to std::function already matches an adaptHandler overload
// }

// // Overload for lambdas (LambdaHandler) - build wrapper manually extracting parameter types
// template <LambdaHandler H>
// static inline auto wrapHandler(H handler) {
// 	using traits = function_traits<decltype(&H::operator())>;
// 	using Req = std::remove_reference_t<std::tuple_element_t<0, typename traits::args_tuple>>;
// 	using Res = std::remove_reference_t<std::tuple_element_t<1, typename traits::args_tuple>>;
// 	return [handler](Request &baseReq, Response &baseRes, const NextFunction &next) {
// 		handler(static_cast<Req &>(baseReq), static_cast<Res &>(baseRes));
// 	};
// }

template <LambdaHandler H>
static inline auto wrapHandler(H handler) {
	using traits = function_traits<decltype(&H::operator())>;
	using Req = std::remove_reference_t<std::tuple_element_t<0, typename traits::args_tuple>>;
	using Res = std::remove_reference_t<std::tuple_element_t<1, typename traits::args_tuple>>;
	constexpr bool has_next = (traits::arity == 3);
	if constexpr(has_next) {
		return [handler](Request &baseReq, Response &baseRes, const NextFunction &next) {
			handler(static_cast<Req &>(baseReq), static_cast<Res &>(baseRes), next);
		};
	}
	else {
		return [handler](Request &baseReq, Response &baseRes, const NextFunction &next) {
			handler(static_cast<Req &>(baseReq), static_cast<Res &>(baseRes));
		};
	}
}

// ==================
//  End of trickery
// ==================

template <HandlerLike... H>
static inline auto getHandlers(H &&... handlers) {
	return std::array<RequestHandler, sizeof...(H)>{wrapHandler(std::forward<H>(handlers))...};
}

class Layer {

  public: // temp while debugging
//   protected:
	const String path;
	const bool caseSensitive;
	const bool strict;
	const bool end;

  public:
	Layer(const String &path, bool caseSensitive = false, bool strict = false, bool end = true) :
	  path(path),
	  caseSensitive(caseSensitive),
	  strict(strict),
	  end(end) {}

	virtual ~Layer() {}

	const String &getPath() const {
		return path;
	}

	virtual void handleRequest(Request &req, Response &res, const NextFunction &next) = 0;
	virtual void handleError(const String &error, Request &req, Response &res, const NextFunction &next) = 0;
	virtual bool isRoute() const { return false; }

	virtual bool match(const String &pathname) {
		//TODO: matching with regex, handle params

		// fast path non-ending match for / (any path matches)
		if(!end && path == "/") {
			return true;
		}

		String path1 = path;
		String path2 = pathname;
		if(!caseSensitive) {
			path1.toLowerCase();
			path2.toLowerCase();
		}
		if(!strict) {
			if(path1.endsWith("/")) {
				path1.remove(path1.length() - 1);
			}
			if(path2.endsWith("/")) {
				path2.remove(path2.length() - 1);
			}
		}
		if(end) {
			return path1 == path2;
		}
		return path2.startsWith(path1);
	}
};


class Socket {

  public: //temp while debugging
//   protected:

	httpd_handle_t _server;
	int _socketFd;

  public:

	Socket(httpd_handle_t server, int socketFd) :
	  _server(server),
	  _socketFd(socketFd){}

	size_t read(char* buf, size_t len) const {
		return httpd_socket_recv(_server, _socketFd, buf, len, 0);
	}

	size_t send(const char* buf, size_t len) const {
		return httpd_socket_send(_server, _socketFd, buf, len, 0);
	}

	IPAddress localIP() const {
		sockaddr_in6 addr;
		socklen_t addr_len = sizeof(addr);
		if(getsockname(_socketFd, (sockaddr*)&addr, &addr_len) == 0) {
			//is this correct? https://esp32.com/viewtopic.php?t=8317
			return IPAddress(addr.sin6_addr.un.u32_addr[3]);
		}
		return IPAddress();
	}

	IPAddress remoteIP() const {
		//https://esp32.com/viewtopic.php?t=8680
		sockaddr_in6 addr;
		socklen_t addr_len = sizeof(addr);
		if(getpeername(_socketFd, (sockaddr*)&addr, &addr_len) == 0) {
			return IPAddress(addr.sin6_addr.un.u32_addr[3]);
		}
		return IPAddress();
	}

	int _getSocketFd() const {
		return _socketFd;
	}

	bool operator==(const Socket &other) const {
		return _server == other._server && _socketFd == other._socketFd;
	}
};

// const std::map<int, const char*> statusMessages = {
// 	{100, "Continue"                       },
// 	{101, "Switching Protocols"            },
// 	{102, "Processing"                     },
// 	{103, "Early Hints"                    },
// 	{200, "OK"                             },
// 	{201, "Created"                        },
// 	{202, "Accepted"                       },
// 	{203, "Non-Authoritative Information"  },
// 	{204, "No Content"                     },
// 	{205, "Reset Content"                  },
// 	{206, "Partial Content"                },
// 	{207, "Multi-Status"                   },
// 	{208, "Already Reported"               },
// 	{226, "IM Used"                        },
// 	{300, "Multiple Choices"               },
// 	{301, "Moved Permanently"              },
// 	{302, "Found"                          },
// 	{303, "See Other"                      },
// 	{304, "Not Modified"                   },
// 	{305, "Use Proxy"                      },
// 	{307, "Temporary Redirect"             },
// 	{308, "Permanent Redirect"             },
// 	{400, "Bad Request"                    },
// 	{401, "Unauthorized"                   },
// 	{402, "Payment Required"               },
// 	{403, "Forbidden"                      },
// 	{404, "Not Found"                      },
// 	{405, "Method Not Allowed"             },
// 	{406, "Not Acceptable"                 },
// 	{407, "Proxy Authentication Required"  },
// 	{408, "Request Timeout"                },
// 	{409, "Conflict"                       },
// 	{410, "Gone"                           },
// 	{411, "Length Required"                },
// 	{412, "Precondition Failed"            },
// 	{413, "Payload Too Large"              },
// 	{414, "URI Too Long"                   },
// 	{415, "Unsupported Media Type"         },
// 	{416, "Range Not Satisfiable"          },
// 	{417, "Expectation Failed"             },
// 	{418, "I'm a Teapot"                   },
// 	{421, "Misdirected Request"            },
// 	{422, "Unprocessable Entity"           },
// 	{423, "Locked"                         },
// 	{424, "Failed Dependency"              },
// 	{425, "Too Early"                      },
// 	{426, "Upgrade Required"               },
// 	{428, "Precondition Required"          },
// 	{429, "Too Many Requests"              },
// 	{431, "Request Header Fields Too Large"},
// 	{451, "Unavailable For Legal Reasons"  },
// 	{500, "Internal Server Error"          },
// 	{501, "Not Implemented"                },
// 	{502, "Bad Gateway"                    },
// 	{503, "Service Unavailable"            },
// 	{504, "Gateway Timeout"                },
// 	{505, "HTTP Version Not Supported"     },
// 	{506, "Variant Also Negotiates"        },
// 	{507, "Insufficient Storage"           },
// 	{508, "Loop Detected"                  },
// 	{509, "Bandwidth Limit Exceeded"       },
// 	{510, "Not Extended"                   },
// 	{511, "Network Authentication Required"}
// };

constexpr const char* getStatusMessage(int code) {
	switch(code) {
		case 100: return "Continue";
		case 101: return "Switching Protocols";
		case 102: return "Processing";
		case 103: return "Early Hints";
		case 200: return "OK";
		case 201: return "Created";
		case 202: return "Accepted";
		case 203: return "Non-Authoritative Information";
		case 204: return "No Content";
		case 205: return "Reset Content";
		case 206: return "Partial Content";
		case 207: return "Multi-Status";
		case 208: return "Already Reported";
		case 226: return "IM Used";
		case 300: return "Multiple Choices";
		case 301: return "Moved Permanently";
		case 302: return "Found";
		case 303: return "See Other";
		case 304: return "Not Modified";
		case 305: return "Use Proxy";
		case 307: return "Temporary Redirect";
		case 308: return "Permanent Redirect";
		case 400: return "Bad Request";
		case 401: return "Unauthorized";
		case 402: return "Payment Required";
		case 403: return "Forbidden";
		case 404: return "Not Found";
		case 405: return "Method Not Allowed";
		case 406: return "Not Acceptable";
		case 407: return "Proxy Authentication Required";
		case 408: return "Request Timeout";
		case 409: return "Conflict";
		case 410: return "Gone";
		case 411: return "Length Required";
		case 412: return "Precondition Failed";
		case 413: return "Payload Too Large";
		case 414: return "URI Too Long";
		case 415: return "Unsupported Media Type";
		case 416: return "Range Not Satisfiable";
		case 417: return "Expectation Failed";
		case 418: return "I'm a Teapot";
		case 421: return "Misdirected Request";
		case 422: return "Unprocessable Entity";
		case 423: return "Locked";
		case 424: return "Failed Dependency";
		case 425: return "Too Early";
		case 426: return "Upgrade Required";
		case 428: return "Precondition Required";
		case 429: return "Too Many Requests";
		case 431: return "Request Header Fields Too Large";
		case 451: return "Unavailable For Legal Reasons";
		case 500: return "Internal Server Error";
		case 501: return "Not Implemented";
		case 502: return "Bad Gateway";
		case 503: return "Service Unavailable";
		case 504: return "Gateway Timeout";
		case 505: return "HTTP Version Not Supported";
		case 506: return "Variant Also Negotiates";
		case 507: return "Insufficient Storage";
		case 508: return "Loop Detected";
		case 509: return "Bandwidth Limit Exceeded";
		case 510: return "Not Extended";
		case 511: return "Network Authentication Required";
		default: return nullptr;
	}
}

/**
 * Encode a URL to a percent-encoded form, excluding already-encoded sequences.
 *
 * This function will take an already-encoded URL and encode all the non-URL
 * code points. This function will not encode the "%" character unless it is
 * not part of a valid sequence (`%20` will be left as-is, but `%foo` will
 * be encoded as `%25foo`).
 *
 * This encode is meant to be "safe" and does not throw errors. It will try as
 * hard as it can to properly encode the given URL, including replacing any raw,
 * unpaired surrogate pairs with the Unicode replacement character prior to
 * encoding.
 *
 * @param {string} url
 * @return {string}
 * @public
 */
static String encodeUrl(const String& url) {
	/**
	* RegExp to match non-URL code points, *after* encoding (i.e. not including "%")
	* and including invalid escape sequences.
	* @private
	*/
	// const char* ENCODE_CHARS_REGEXP = "/(?:[^\x21\x23-\x3B\x3D\x3F-\x5F\x61-\x7A\x7C\x7E]|%(?:[^0-9A-Fa-f]|[0-9A-Fa-f][^0-9A-Fa-f]|$))+/g";

	/**
	* RegExp to match unmatched surrogate pair.
	* @private
	*/
	// const char* UNMATCHED_SURROGATE_PAIR_REGEXP = "/(^|[^\uD800-\uDBFF])[\uDC00-\uDFFF]|[\uD800-\uDBFF]([^\uDC00-\uDFFF]|$)/g"

	/**
	* String to replace unmatched surrogate pair with.
	* @private
	*/
	// const char UNMATCHED_SURROGATE_PAIR_REPLACE = '$1\uFFFD$2'
	//   return String(url)
	//     .replace(UNMATCHED_SURROGATE_PAIR_REGEXP, UNMATCHED_SURROGATE_PAIR_REPLACE)
	//     .replace(ENCODE_CHARS_REGEXP, encodeURI);
	return url;
}

} // namespace express
