#pragma once

#include "common.h"

#include "Request.h"
#include "Response.h"

namespace express {

class Server {

  protected:

	httpd_handle_t _server = nullptr;
	RequestHandler _handler = nullptr;

  public:
	Server(RequestHandler handler) :
	  _handler(handler) {}

	virtual ~Server() {
		this->close();
	}

	virtual bool listen(uint16_t port = 80) {

		// Generate default configuration
		httpd_config_t conf = HTTPD_DEFAULT_CONFIG();

		conf.server_port = port;
		conf.stack_size = 65535;
		conf.uri_match_fn = httpd_uri_match_wildcard;

		// Start the httpd server
		express_log_d("Starting server on port %d (httpd_start)", port);
		esp_err_t status = httpd_start(&_server, &conf);
		if(status != ESP_OK) {
			express_log_e("httpd_start failed, error: %s", esp_err_to_name(status));
			return false;
		}

		// Register catch-all handler
		if(!this->_idf_register_handler()) {
			this->close();
			return false;
		}
		return true;
	}

	virtual void close() {
		if(_server != NULL) {
			express_log_d("Stopping server (httpd_stop)");
			httpd_stop(_server);
			_server = NULL;
		}
	}

  protected:

	bool _idf_register_handler() {
		httpd_uri_t handler = {
			.uri = "*",
			.method = (httpd_method_t)HTTP_ANY,
			.handler = this->_idf_handle_all,
			.user_ctx = this
		};
		express_log_d("Registering * URI handler (httpd_register_uri_handler)");
		if(httpd_register_uri_handler(_server, &handler) != ESP_OK) {
			express_log_e("httpd_register_uri_handler failed");
			return false;
		}
		return true;
	}

	static esp_err_t _idf_handle_all(httpd_req_t* req) {
		express_log_d("Handling idf request for path %s", req->uri);
		if(req == nullptr || req->user_ctx == nullptr) {
			express_log_e("Invalid request or user_ctx is null");
			return ESP_FAIL;
		}
		Server* server = static_cast<Server*>(req->user_ctx);
		if(!server->_handler) {
			express_log_w("No server handler defined");
			return ESP_FAIL;
		}

		auto request = std::make_unique<Request>(req);
		auto response = std::make_unique<Response>(*request);

		NextFunction next([&response](const String &error) {
			express_log_d("Executing fallback next handler");
			if(!error.isEmpty()) {
				// httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, error.c_str());
				response->status(500).send(error);
			}
			else {
				// httpd_resp_send_404(req);
				response->status(404).send("Not found");
			}
		});
		express_log_d("Calling server handler");
		return ESP_OK;
	}
};

// static const uint8_t ssl_key[] =
// 	"-----BEGIN PRIVATE KEY-----\n"
// 	"MIIEvgIBADANBgkqhkiG9w0BAQEFAASCBKgwggSkAgEAAoIBAQCwYp7epz++0QkH\n"
// 	"JioMD7U7BitLgpcYPi8Cid1l7snt6Kp546iQsDBJ3l8xnRtPU7ANEsjT8KxIHmyw\n"
// 	"h/NGp94FlOKRw3ahh3yUGtowS9vdHv+S+TAfuj07NjSnKIyv5KnGZJ+fDFl4Q1tT\n"
// 	"aQJybY1Z4itirL6/2CGEm8g/iYhLNDBsRMfpDpfXe4URyWiM3Rhf7ztqZdveb9al\n"
// 	"3pAJZIDTLWCFQI1MvQjKamkAQkES/gZj0iUZFwbGJPBj54nkuLFLKedw7DbwgrVg\n"
// 	"0+n3fQ9b/gQepw5PxQjyobY2DsDgGZV+MFjUmaUTa+XX68SrG4wJ+DwrkdmpHReB\n"
// 	"vFi1Hg1hAgMBAAECggEAaTCnZkl/7qBjLexIryC/CBBJyaJ70W1kQ7NMYfniWwui\n"
// 	"f0aRxJgOdD81rjTvkINsPp+xPRQO6oOadjzdjImYEuQTqrJTEUnntbu924eh+2D9\n"
// 	"Mf2CAanj0mglRnscS9mmljZ0KzoGMX6Z/EhnuS40WiJTlWlH6MlQU/FDnwC6U34y\n"
// 	"JKy6/jGryfsx+kGU/NRvKSru6JYJWt5v7sOrymHWD62IT59h3blOiP8GMtYKeQlX\n"
// 	"49om9Mo1VTIFASY3lrxmexbY+6FG8YO+tfIe0tTAiGrkb9Pz6tYbaj9FjEWOv4Vc\n"
// 	"+3VMBUVdGJjgqvE8fx+/+mHo4Rg69BUPfPSrpEg7sQKBgQDlL85G04VZgrNZgOx6\n"
// 	"pTlCCl/NkfNb1OYa0BELqWINoWaWQHnm6lX8YjrUjwRpBF5s7mFhguFjUjp/NW6D\n"
// 	"0EEg5BmO0ePJ3dLKSeOA7gMo7y7kAcD/YGToqAaGljkBI+IAWK5Su5yldrECTQKG\n"
// 	"YnMKyQ1MWUfCYEwHtPvFvE5aPwKBgQDFBWXekpxHIvt/B41Cl/TftAzE7/f58JjV\n"
// 	"MFo/JCh9TDcH6N5TMTRS1/iQrv5M6kJSSrHnq8pqDXOwfHLwxetpk9tr937VRzoL\n"
// 	"CuG1Ar7c1AO6ujNnAEmUVC2DppL/ck5mRPWK/kgLwZSaNcZf8sydRgphsW1ogJin\n"
// 	"7g0nGbFwXwKBgQCPoZY07Pr1TeP4g8OwWTu5F6dSvdU2CAbtZthH5q98u1n/cAj1\n"
// 	"noak1Srpa3foGMTUn9CHu+5kwHPIpUPNeAZZBpq91uxa5pnkDMp3UrLIRJ2uZyr8\n"
// 	"4PxcknEEh8DR5hsM/IbDcrCJQglM19ZtQeW3LKkY4BsIxjDf45ymH407IQKBgE/g\n"
// 	"Ul6cPfOxQRlNLH4VMVgInSyyxWx1mODFy7DRrgCuh5kTVh+QUVBM8x9lcwAn8V9/\n"
// 	"nQT55wR8E603pznqY/jX0xvAqZE6YVPcw4kpZcwNwL1RhEl8GliikBlRzUL3SsW3\n"
// 	"q30AfqEViHPE3XpE66PPo6Hb1ymJCVr77iUuC3wtAoGBAIBrOGunv1qZMfqmwAY2\n"
// 	"lxlzRgxgSiaev0lTNxDzZkmU/u3dgdTwJ5DDANqPwJc6b8SGYTp9rQ0mbgVHnhIB\n"
// 	"jcJQBQkTfq6Z0H6OoTVi7dPs3ibQJFrtkoyvYAbyk36quBmNRjVh6rc8468bhXYr\n"
// 	"v/t+MeGJP/0Zw8v/X2CFll96\n"
// 	"-----END PRIVATE KEY-----";

static const uint8_t ssl_key[] = R"(-----BEGIN PRIVATE KEY-----
MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQDCbfKQzUoXZkSd
s5HCMxokOb2I2dbB6fR0R6ZFqCZKQO4wMC0Ywo2vl4tXlc8tNVOzlvZSsNikBqL2
M03Qyijzm6xHvjPaPrA62JqtHDBXnsky1FFnLt5Mu3KNmd1Pu4p3i/cih5oXSOWf
ypSWjQY0GIwIvXyogxwtqm83uaDKcNViPPx+6I/z5JCR5jEakJGs3GRtfkyfNQz7
OnW/5p2TqyHxEpq35BnHF6PClcsnVA5vEeGM82IuF9QQ6WOzyk3C4Khg8m4Dhs2j
zIotXdFd3RwCuuSmc+TCCg08VyQnDBkFM0ueiABNb5WANUhG1FX3y0sJnly0wYmU
l87Va/cTAgMBAAECggEAIAmb8a5SKh7o6Y+AUh63jQaSq60xjQxvAoYX6Nx3Sr7+
QKR/mdfdHvT6ufjuhYWHAE280w1e9VA+pBD6HpBhRRr+vWejBbBUu62bdzDw6k84
2g5QR49ahAxTKPAUnqHJhD9k/qSXiISziawI5fHg9s6grIQEuYO5LfEqmGUXEKRT
i6tdtlvTJXs0cQ3l1il3g5zXQx7PIqPLS71a4rkzf4WMwYSnG2XiFAwDjYUHpyv9
Mpvsp5gomdjgdtq4afSWzQda2bkhpW8U/L4kWqhoir5hols17FIUiKxBNH/Jt0jH
nAFOCm84EpZy51SFFvFBza3zDomjlJztKqrA/k6H2QKBgQDjD6yk0HTY4tnkfXGv
ZXnE8evIwqoXBW5n7VnksE19Mhn38TEsEKRB6YlthLjChoKjhcnE6ybkCMrQCVjp
K2MqigDp5eOKDct1fInhqgOBTyqcB55F4INxH3Wqk8Zh6XzPQDEmn0u+6T5SJu1x
MasyIzTb4rwITDowEMjol0sWvwKBgQDbNZjqPONVjpRt0nModAhq/SpuArqNtHJf
LiYzIuSHmmmjxm53rx62/K3eZg4HmqOoDux7d48vRqrcKaAYL0rWqUKNmOeBlzkL
931sQegLqYvHe+7urFY5fYhGSdAqu/7HjuPMxRQiDofZXWtLU08xpwffh664G/56
HsB4dZBorQKBgEurwJyYwCg7yeQFDmsmxWMmQK8CeQ79B2NpTYkSXHC5zr+7yOhn
j2ZL/znZfn2NuGHox2px998NMxIL226xv/XAUjehHqi2mjTIUWc8criYepnPTCb7
gLKlimBTqUyeNLMZMIgvlF3Ge7eDM6SCqgwmgYo6UPHu/YFhRqOFMEgfAoGBAJSp
E4v/QPj72cNkzn4nurG8ATNcHGIPduT/qh5R0oP3/x53auE13PGiCNPjiC41/Djz
7gKJgYxBM4xdmlnscKeFYEIg6Rekk6Z+8Asj4xdNoyLk9JPeQhd4/5sTYd4pYk65
o9lx6gZyrkSGK0aJOBLnQNqh7KalLX5qLoNCz219AoGAF4RztqkwYoo8v+f0bmzc
E4yMb82KfMyD5IydPkm3WHlzmCjJZqv1gE9XsKM1oKH5AvgA7kQQAtQGYyu79oIr
k0WyO5TydD3K8g6yUCXvwdxhzSzjoIUTJ3Yjhowhs5QWcWrJjqNObQ8KOe8unzhB
4u1lZwWs8rtI/hQ5KfbN4uw=
-----END PRIVATE KEY-----)";

// static const uint8_t ssl_cert[] =
// 	"-----BEGIN CERTIFICATE-----\n"
// 	"MIIDOzCCAiOgAwIBAgIUG/S51QF4EeUkdaqg54oogqIKBZkwDQYJKoZIhvcNAQEL\n"
// 	"BQAwJTEjMCEGA1UEAwwaRVNQMzIgSFRUUFMgc2VydmVyIGV4YW1wbGUwHhcNMjUw\n"
// 	"NDAyMDcwMzI2WhcNMzUwMzMxMDcwMzI2WjAlMSMwIQYDVQQDDBpFU1AzMiBIVFRQ\n"
// 	"UyBzZXJ2ZXIgZXhhbXBsZTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEB\n"
// 	"ALBint6nP77RCQcmKgwPtTsGK0uClxg+LwKJ3WXuye3oqnnjqJCwMEneXzGdG09T\n"
// 	"sA0SyNPwrEgebLCH80an3gWU4pHDdqGHfJQa2jBL290e/5L5MB+6PTs2NKcojK/k\n"
// 	"qcZkn58MWXhDW1NpAnJtjVniK2Ksvr/YIYSbyD+JiEs0MGxEx+kOl9d7hRHJaIzd\n"
// 	"GF/vO2pl295v1qXekAlkgNMtYIVAjUy9CMpqaQBCQRL+BmPSJRkXBsYk8GPnieS4\n"
// 	"sUsp53DsNvCCtWDT6fd9D1v+BB6nDk/FCPKhtjYOwOAZlX4wWNSZpRNr5dfrxKsb\n"
// 	"jAn4PCuR2akdF4G8WLUeDWECAwEAAaNjMGEwHQYDVR0OBBYEFMnmdJKOEepXrHI/\n"
// 	"ivM6mVqJgAX8MB8GA1UdIwQYMBaAFMnmdJKOEepXrHI/ivM6mVqJgAX8MA8GA1Ud\n"
// 	"EwEB/wQFMAMBAf8wDgYDVR0PAQH/BAQDAgKEMA0GCSqGSIb3DQEBCwUAA4IBAQBP\n"
// 	"AgAagM33DqsDi+UArUxEoqmov1rH0PHXnd/a6Ct/IvNzr0qUH8hW4Lv0tWHfOJY8\n"
// 	"pCf7bkejxXlhP/QHb6M+sobN9tN/WupEaeqNg4pCWi+6Caj2uFW9vkQQf2j50lMg\n"
// 	"R0oxnd6SMEQArzy3f3yYRp8rliPERY6F2Rtb9HJNh53K51FE60xONPLZ/1dtSgDB\n"
// 	"KcJseZfhg6oAUSLjFCYJEn5xa7CsIuQ8Jx2xMo4IkU44BJ8TJS4zw/hP1/vVjjvS\n"
// 	"uU2Z0ZOUCQ78/3eMnsFfLMtDUYqXPyhNogm51GeHOR6dk+ICQ+c5gCDkJUnOTqzg\n"
// 	"G2JUmXAXxJoUZDfalijl\n"
// 	"-----END CERTIFICATE-----";

static const uint8_t ssl_cert[] = R"(-----BEGIN CERTIFICATE-----
MIIDOzCCAiOgAwIBAgIUMhNN1huIdOkcRnzeG6FuLyTHJfYwDQYJKoZIhvcNAQEL
BQAwJTEjMCEGA1UEAwwaRVNQMzIgSFRUUFMgc2VydmVyIGV4YW1wbGUwHhcNMjYw
MjEwMjMwNTEzWhcNMzYwMjA4MjMwNTEzWjAlMSMwIQYDVQQDDBpFU1AzMiBIVFRQ
UyBzZXJ2ZXIgZXhhbXBsZTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEB
AMJt8pDNShdmRJ2zkcIzGiQ5vYjZ1sHp9HRHpkWoJkpA7jAwLRjCja+Xi1eVzy01
U7OW9lKw2KQGovYzTdDKKPObrEe+M9o+sDrYmq0cMFeeyTLUUWcu3ky7co2Z3U+7
ineL9yKHmhdI5Z/KlJaNBjQYjAi9fKiDHC2qbze5oMpw1WI8/H7oj/PkkJHmMRqQ
kazcZG1+TJ81DPs6db/mnZOrIfESmrfkGccXo8KVyydUDm8R4YzzYi4X1BDpY7PK
TcLgqGDybgOGzaPMii1d0V3dHAK65KZz5MIKDTxXJCcMGQUzS56IAE1vlYA1SEbU
VffLSwmeXLTBiZSXztVr9xMCAwEAAaNjMGEwHQYDVR0OBBYEFD6OYHr4nF8GFbau
R2GcBwvKdfXwMB8GA1UdIwQYMBaAFD6OYHr4nF8GFbauR2GcBwvKdfXwMA8GA1Ud
EwEB/wQFMAMBAf8wDgYDVR0PAQH/BAQDAgKEMA0GCSqGSIb3DQEBCwUAA4IBAQC9
uvLVcA/b6/+p1zHMF8pL0ppt0JJBOtVXd38KoFVjp7PG9Sre4dkPs9/qypzMAnXi
wa1RJvIIUNTcevYhIQ3MG40vHGHsvNbco5DZI5D3C4Ycd8r2uBgtNZSba4/HOF2H
W9p6ogxQjyfi/noIOTT/YOakgajFmYJGCJqs6WMoa+UAT8/EN51DM1FJ9wybkmAS
qL9QfTHebOGpeJweO9T3BumJTkFo5yJbUY316qbMzcNnk1Trm7ZK0xQXitwN3p8Y
IFLwJDYuGWVlAX2xs6KdsIVo8f67p4pSbvemY8zE7axS+D3f4BSJNLLkW4xvCBg4
5we01pzSe9MHsLlu63xl
-----END CERTIFICATE-----)";

class SecureServer : public Server {

  public:
	SecureServer(RequestHandler handler) :
	  Server(handler) {}

	bool listen(uint16_t port = 443) override {

		// Generate default configuration
		httpd_ssl_config_t conf = HTTPD_SSL_CONFIG_DEFAULT();

		conf.port_secure = port;
		conf.httpd.stack_size = 20480;
		conf.httpd.max_open_sockets = 8;
		conf.httpd.uri_match_fn = httpd_uri_match_wildcard;

		// Setup certificates
		conf.servercert = ssl_cert;
		conf.servercert_len = sizeof(ssl_cert);

		conf.prvtkey_pem = ssl_key;
		conf.prvtkey_len = sizeof(ssl_key);

		// Start the httpd server
		express_log_d("Starting server on port %d (httpd_ssl_start)", port);
		if(httpd_ssl_start(&_server, &conf) != ESP_OK) {
			express_log_e("httpd_ssl_start failed");
			return false;
		}

		// Register catch-all handler
		if(!this->_idf_register_handler()) {
			this->close();
			return false;
		}
		return true;
	}

	void close() override {
		if(_server != NULL) {
			log_d("Stopping server (httpd_ssl_stop)");
			httpd_ssl_stop(_server);
			_server = NULL;
		}
	}
};

} // namespace express
