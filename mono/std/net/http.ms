[namespace]http
|   [struct]Response
|   |   i32 status = 0
|   |   array<string> headers = []
|   |   array<u8> body = []
|   |
|   |   [result<string>]text()
|   |   |   return ms_bytes_to_string(self.body)
|
|   [result<Response>]request(string: method, string: url, array<string>: headers, array<u8>: body)
|   |   Response response = Response()
|   |   i32 status = ms_http_request(method, url, headers, body, response.headers, response.body)?
|   |   if status < 100 or status > 599: return err("http: invalid response status")
|   |   response.status = status
|   |   return ok(response)
|
|   [result<Response>]get(string: url)
|   |   return request("GET", url, [], [])
