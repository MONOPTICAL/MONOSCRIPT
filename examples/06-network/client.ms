use
|> mono.net.http
|> mono.core.os

[string]statusLabel(i32: status) @pure
|   requires status >= 100 and status <= 599
|   array<string> labels = ["informational", "success", "redirect", "client error", "server error"]
|   return labels[status / 100 - 1]

[result<void>]fetch(string: url)
|   http.Response response = http.get(url)?
|   i32 status = response.status
|   if status < 100 or status > 599: return err("unexpected status")
|   echo("" + status + " " + statusLabel(status))
|   string text = response.text()?
|   echo(text)
|   return ok()

[i32]main()
|   array<string> args = os.args()
|   if len(args) != 1
|   |   eecho("usage: ms run client.ms URL")
|   |   return 1
|   fetch(args[0])? else: eecho(error.error); return 1
|   return 0
