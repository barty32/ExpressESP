# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

ExpressESP is a C++20, almost entirely header-only port of the Node.js **Express** API to ESP32 (Arduino framework, pioarduino `platform-espressif32`), built on ESP-IDF's `esp_http_server` / `esp_https_server`. The design deliberately mirrors Express's JavaScript source (router/route/layer structure, `next()` semantics, `req.baseUrl`/`req.url` rewriting, `_getProtohost`, etc.). When implementing a missing feature, follow how Express itself does it and keep names and behavior aligned with it.

The only dependency is `bblanchon/ArduinoJson` (see `library.json`). It is enabled by `EXPRESS_USE_ARDUINOJSON` in `include/common.h`.

## Building and testing

This library has no build setup of its own. It is developed inside a host PlatformIO project two levels up (`../../`, i.e. `express/`). That project's `platformio.ini` targets `esp32-c6-wroom-1` and uses `lib_ldf_mode = off`, a debug build and `CORE_DEBUG_LEVEL=5`. Its `src/main.cpp` is the test application that registers the routes used by the tests.

Run these from the host project root (`../../`):

```sh
pio run                      # build
pio run -t upload            # flash
pio device monitor           # serial monitor (115200, esp32_exception_decoder)
```

**Tests** are black-box HTTP tests in `test/js/index.ts`. The script uses top-level `await` and `fetch` to send requests to the running device and checks the status, headers and body against expected values. To run them:
1. Flash the host project. Its `src/main.cpp` must define the routes the test expects.
2. Set `HOST` at the top of `index.ts` to the device's IP address.
3. Run `deno run --allow-net test/js/index.ts`.

The current test file was written quickly by hand. There is no single-test filter, so to run one case, comment out the other `testRoute(...)` calls. You may replace it with a better test setup if your work needs one. When you add a route test, add the matching handler to `../../src/main.cpp`.

`examples/main.cpp` is out of date and does not compile. Do not treat it as a reference for the current API. New examples will be requested separately.

## Architecture

The public entry point is `include/ExpressESP.h`, which includes everything else. All types are in `namespace express`.

**Request flow:**
1. `Server` (`Server.h`) calls `httpd_start`. It registers a single wildcard `"*"` / `HTTP_ANY` URI handler (`_idf_handle_all`), so ESP-IDF does no routing. All routing happens in this library.
2. For each request, `_idf_handle_all` creates a `Request` and a `Response` on the heap. It also builds a final fallback `NextFunction`: an error string produces a 500, and an empty one produces a 404. Then it calls the server's `RequestHandler`.
3. `HTTP::createServer(app)` / `HTTPS::createServer(app)` (in `ExpressESP.h`) wrap an `Application` in that handler. They return a reference to a server allocated with `new`; release it with `deleteServer`. `Application::listen()` is currently an empty stub, so start the server through `HTTP`/`HTTPS`.
4. `Application::handle` sets `req.app`/`res.app` and passes the request to its `Router`. A sub-app mounted with `app.use(path, otherApp)` becomes a middleware layer that calls into the other app.
5. `Router::handle` walks a `std::list<std::unique_ptr<Layer>>`. There are two kinds of layer:
   - `MiddlewareLayer` (`use`): matches by prefix (`end=false`). Before calling the handler, the router removes the matched prefix from `req.url` and adds it to `req.baseUrl`, then restores both for the next layer.
   - `RouteLayer` (`get`/`post`/`route(...)`/...): matches the exact path (`end=true`) and calls `Route::dispatch`. That method walks the route's per-method `HandlerLayer`s; a HEAD request falls back to GET when the route has no HEAD handler.
6. `NextFunction` (`common.h`) is a wrapper around a callable. Calling it with no argument means success; a string argument means an error. It also accepts the special Express values `"route"` (skip the rest of this route) and `"router"` (leave the router). Once there is a pending error, only middleware layers run, through `handleError`, and route layers are skipped.

**`next()` is synchronous.** The router loop runs while `shouldContinue` is true, and calling `next` sets that flag. If a handler returns without calling `next` or sending a response, the request stops there. Asynchronous continuation is not supported.

**Handler type adaptation** (`common.h`, the "trickery" section): the `HandlerLike` concept and `wrapHandler` accept lambdas taking `(Req&, Res&)` or `(Req&, Res&, const NextFunction&)`. Here `Req`/`Res` can be any subclass of `Request`/`Response`, such as `JsonRequest`. `wrapHandler` uses `function_traits` to `static_cast` the base references to those types. It does not check the types at runtime, so a handler declared with `JsonRequest&` must only receive requests where that cast is valid. Plain function pointers are not supported yet (marked TODO).

**Path matching** (`Layer::match` in `common.h`) only compares plain strings. It handles case sensitivity and the "strict" trailing-slash option. Route params, regex patterns and wildcards are not implemented, and neither are automatic OPTIONS responses (all marked TODO).

**Other components:**
- `Request.h`: wraps `httpd_req_t*`. Includes `RequestBodyStream`, which exposes the body as an Arduino `Stream`, and `JsonRequest`.
- `Response.h`: an Express-style API (`status`, `send`, `json`, `header`, cookies, `sendStatus`, ...) plus per-response events.
- `Server` events: `Server::on(Events, handler)` stores handlers in a `std::variant` and selects the one to call by its signature. A client disconnect fires the response-level handlers registered through `_addResponseEventHandler(socketFd, ...)`; `EventSource.h` (Server-Sent Events) uses this to remove disconnected clients.
- `EventSource` hands each client connection to ESP-IDF as an async request (`httpd_req_async_handler_begin`), so LRU purging never closes it and the server doesn't read the socket anymore. A dead client is only noticed when a send fails, so the application calls `heartbeat()` periodically. The client list is behind a mutex (events are sent from any task), limited to `maxClients` (the oldest client gets a `close` event and is dropped), and clients can carry a tag (`sendTagged`, `close(tag)`).
- `middleware/cors.h` and `middleware/static.h` (static files served from an `FS`) are ports of the corresponding Express middleware. A JSON body-parser middleware is currently disabled.
- `SecureServer` (`Server.h`) takes a `Certificate` (`Certificate.h`: `fromPem`, `fromFile`, `fromBuffer`) in `SecureServerOptions`. `listen()` checks it and fails when it is invalid, since ESP-IDF would only find out during a handshake.
- Server events: ESP-IDF posts `ESP_HTTP_SERVER_EVENT` globally, for all servers including the HTTPS ones (the `ESP_HTTPS_SERVER_EVENT` connect/disconnect events carry no socket fd, so they are not used). Handlers are registered per server instance, `Connect` is filtered by the local port, `Close` and `Error` fire on every server.

## Scope of changes

Many features are missing or broken; the TODOs and commented-out code are known. The library is being upgraded one part at a time. Change only what the task needs. Do not refactor, fix or clean up unrelated code unless asked. If you notice something unrelated that should change, mention it or ask first.

## Conventions and gotchas

- Use `express_log_{v,d,i,w,e}` for logging. In `common.h`, `v` and `d` are defined as no-ops (`log_none`). To see debug output, point them at `log_v`/`log_d` (or the commented-out `ESP_LOG*` versions).
- The `Router` and `Application` method helpers are generated by an `HTTP_HANDLER(method)` macro. DELETE is spelled `delete_`.
- Strings: see "String type" below.
- Server stack sizes are 16 KB for HTTP and 20 KB for HTTPS by default (`ServerOptions::stackSize`), and `lru_purge_enable` is on. `maxOpenSockets + 3` per server must fit in `CONFIG_LWIP_MAX_SOCKETS`. Deep handler chains and large stack buffers run inside the httpd task.
- Some members are `public` with a comment such as `// temp while debugging`. Do not depend on them being part of the API.
- Call member functions through `this->` (`this->_update()`, not `_update()`) so they can't be mistaken for free functions. Member variables are used without it. In a static member function, where there is no `this`, call other static members as `ClassName::fn()`.
- Document public functions with JSDoc-style `/** ... */` comments (`@param`, `@return`, `@throws`, `@see`).

## String type

Existing code uses Arduino `String`. The goal is for the library to work with both Arduino `String` and `std::string`. Only one of them is used in a given build, and a macro chooses which:

```cpp
#if defined(ARDUINO) && !defined(EXPRESS_USE_STD_STRING)
	using string_t = ::String;
#else
	using string_t = std::string;
#endif
```

- **Use `express::string_t` only in new code, or when asked to refactor something.** Do not convert existing `String` code to `string_t` on your own; that is part of the scope rule above. When new code talks to existing code that still takes `String`, keep that boundary as it is.
- Never write `String` or `std::string` directly in new library code. The typedef and the `str::` helpers live in `include/StringUtils.h` (included by `common.h`); add new helpers there. Do not name it `string.h`: `include/` is on the include path, so it would shadow the C `<string.h>`.
- Choose the type with a build flag (`-DEXPRESS_USE_STD_STRING` in `build_flags`), never with a `#define` before the include. The library is header-only, so every translation unit must see the same type.
- Do not write a custom string class that converts to both types. It causes ambiguous overloads, does not work with templates, copies the string on every conversion, and copying Arduino's `WString` would bring LGPL code into an MIT library.

**Allowed on `string_t`.** These work the same way on both types (checked against arduino-esp32's `WString.h`):
- Construction from `const char*`, from `(const char* ptr, len)`, and copy/move from `string_t`.
- `c_str()`, `length()`, `clear()`, `reserve(n)`. Ignore the return value of `reserve`: Arduino returns `bool`, `std::string` returns `void`.
- `operator[]`, and `begin()`/`end()` for range-for loops and `<algorithm>`. Arduino's iterators are raw `char*`.
- `=`, `==`, `!=` with `string_t` or `const char*`. `<`, `>`, `<=`, `>=` between two `string_t` values, for example as map keys.
- `+=` and `+` with `string_t`, `const char*` or `char`.

**Not allowed:**
- Numbers in `+=`, `+` or the constructor. `+= 5` on Arduino appends `"5"`, but on `std::string` it appends the character with code 5. `string_t(5, 'x')` also means something different on each type. Use `str::fromInt` instead.
- Any member that exists on only one type, such as `isEmpty`, `indexOf`, `substring`, `startsWith`, `toLowerCase`, `toInt`, `empty`, `find`, `substr` or `size`. Use the helper functions in `namespace express::str` instead: `isEmpty`, `indexOf`, `lastIndexOf`, `substring`, `startsWith`, `endsWith`, `toLower`, `equalsIgnoreCase`, `toInt`, `fromInt`, `append(s, ptr, len)`. Add a helper when one is missing; they are small, and all they do is call the matching member on each type.
