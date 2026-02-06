

#include <EspressESP.h>


using namespace express;

HTTP http;
HTTPS https;
auto app = express();

void setup() {

	app.use([](Request &req, Response &res, const NextFunction &next) {
		//middleware example
		Serial.println("Middleware executed");
		next();
	});

	app.get("/", [](Request &req, Response &res, const NextFunction &next) {
		res.send("Hello World from ExpressESP!");
	});

	app.post("/data", [](Request &req, Response &res, const NextFunction &next) {
		res.sendStatus(200);
	});

	// -- 1

	app.listen(80, []() {
		Serial.println("ExpressESP server started on port 80");
	});

	// -- 2

	HTTP.createServer(app).listen(80, []() {
		Serial.println("HTTP server started on port 80");
	});

	HTTPS.createServer(ssloptions, app).listen(443, []() {
		Serial.println("HTTPS server started on port 443");
	});

	// -- 3

	auto server = HTTP.createServer(app);
	server.listen(80, []() {
		Serial.println("HTTP server started on port 80");
	});

	//then

	server.close();
	HTTP.deleteServer(server);


	

}




void loop() {
}



