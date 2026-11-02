export { };

const HOST = "http://192.168.1.195";
// const HOST = "http://localhost:3000";


console.log("Testing ExpressESP webserver...");
console.log("ESP32 running at " + HOST);


type ExpectedData = {
	status: number;
	headers: Record<string, string | string[] | null>;
	body: string;
}


function testRoute(input: RequestInfo | URL, init?: RequestInit) {
	const path = new URL(input instanceof Request ? input.url : input).pathname;

	console.log(`\u001b[1;36m Testing route: ${path}\u001b[0m`);
	return {
		expect: async (expected: ExpectedData) => {
			try {
				const res = await fetch(input, init);
				if(res.status !== expected.status) {
					throw new Error(`Expected status '${expected.status}' but got '${res.status}'`);
				}

				for(let [key, value] of Object.entries(expected.headers)) {
					let headerValue = res.headers.get(key);
					if(key.toLowerCase() === "content-type") {
						const v1hasCharset = headerValue !== null && headerValue.includes("charset=");
						const v2hasCharset = Array.isArray(value) ? value.some(v => v.includes("charset=")) : value?.includes("charset=");
						if(v1hasCharset && !v2hasCharset) {
							headerValue = headerValue?.split(";")[0].trim() ?? null;
						}
						else if(!v1hasCharset && v2hasCharset) {
							value = Array.isArray(value) ? value.map(v => v.split(";")[0].trim()) : value?.split(";")[0].trim() ?? null;
						}
					}
					if(Array.isArray(value) ? (headerValue !== null && !value.includes(headerValue)) : headerValue !== value) {
						throw new Error(`Expected header '${key}' to be '${value}', but got '${headerValue}'`);
					}
				}

				const body = await res.text();
				if(body !== expected.body) {
					throw new Error(`Expected body '${expected.body}' but got '${body}'`);
				}

				console.log(`\u001b[1;32m Route ${path} passed\u001b[0m`);
			} catch(err) {
				console.error(`\u001b[1;31m Route ${path} failed:`, err, "\u001b[0m");
			}
		}
	}
}

async function wait(ms: number) {
	return new Promise(resolve => setTimeout(resolve, ms));
}



await testRoute(HOST + "/").expect({
	status: 200,
	headers: {
		"Content-Type": "text/html",
		"X-Custom-Header": "Global Middleware"
	},
	body: "Global handler"
});

await wait(200);

await testRoute(HOST + "/auth").expect({
	status: 401,
	headers: {
		"Content-Type": "text/html",
	},
	body: "Unauthorized"
});

await testRoute(HOST + "/auth", {
	headers: {
		"X-Auth-Token": "abcd"
	}
}).expect({
	status: 200,
	headers: {
		"Content-Type": "text/html",
		"X-Custom-Auth": null
	},
	body: "Authenticated!"
});

await testRoute(HOST + "/auth/profile", {
	headers: {
		"X-Auth-Token": "abcd"
	}
}).expect({
	status: 200,
	headers: {
		"Content-Type": "text/html",
	},
	body: "User Profile"
});

await testRoute(HOST + "/auth/x", {
	method: "POST",
	headers: {
		"X-Auth-Token": "abcd"
	}
}).expect({
	status: 200,
	headers: {
		"Content-Type": "text/html",
	},
	body: "Handled any request to /auth/x"
});

await testRoute(HOST + "/auth/x", {
	method: "OPTIONS",
	headers: {
		"X-Auth-Token": "abcd"
	}
}).expect({
	status: 200,
	headers: {
		"Content-Type": "text/html",
	},
	body: "Handled any request to /auth/x"
});




await testRoute(HOST + "/path").expect({
	status: 200,
	headers: {
		"Content-Type": "text/html",
	},
	body: "Hello from /path/"
});

await testRoute(HOST + "/path/").expect({
	status: 200,
	headers: {
		"Content-Type": "text/html",
	},
	body: "Hello from /path/"
});

await testRoute(HOST + "/path/subpath").expect({
	status: 200,
	headers: {
		"Content-Type": "text/html",
	},
	body: "Hello from /path/subpath"
});



await testRoute(HOST + "/api", {
	method: "GET"
}).expect({
	status: 200,
	headers: {
		"Content-Type": "application/json",
	},
	body: "{ \"message\": \"Hello from /api GET\" }"
});

await testRoute(HOST + "/api", {
	method: "POST"
}).expect({
	status: 200,
	headers: {
		"Content-Type": "application/json",
	},
	body: "{ \"message\": \"POST /api response\" }"
});

await testRoute(HOST + "/api", {
	method: "DELETE"
}).expect({
	status: 200,
	headers: {
		"Content-Type": "application/json",
	},
	body: "{ \"message\": \"DELETE /api response\" }"
});

await testRoute(HOST + "/api", {
	method: "HEAD"
}).expect({
	status: 200,
	headers: {
		"Content-Type": "application/json",
	},
	body: ""
});

await testRoute(HOST + "/api", {
	method: "PUT"
}).expect({
	status: 404,
	headers: {},
	body: "404 Fallback"
});

await testRoute(HOST + "/api", {
	method: "OPTIONS",
}).expect({
	status: 200,
	headers: {
		"Allow": "DELETE, GET, HEAD, POST",
		"Content-Type": "text/plain",
	},
	body: "DELETE, GET, HEAD, POST"
});
