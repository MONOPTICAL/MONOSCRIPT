// expect-output: ⚠ worker-2b1d restarted 14 times
// expect-output: skip: expected a decimal integer
// The README hero: flag pods with too many restarts, skip bad lines.
use mono.core.strings, mono.core.parse

[struct]Pod
|   string name = ""
|   i32 restarts = 0

[result<Pod>]parsePod(string: line) @pure
|   array<string> cols = strings.split(line, " ")
|   if len(cols) < 2: return err(1, "bad line: " + line)
|   Pod pod = Pod()
|   pod.name = cols[0]
|   pod.restarts = parse.int32(cols[1])?
|   return ok(pod)

[i32]main()
|   array<string> lines = ["api-7f9c 0", "worker-2b1d 14", "cache-x 3x"]
|   i32 flagged = 0
|   for line in lines
|   |   pod ^= parsePod(line)? else: echo("skip: " + error.error); continue
|   |   if pod.restarts > 10
|   |   |   echo("⚠ " + pod.name + " restarted " + pod.restarts + " times")
|   |   |   flagged = flagged + 1
|   return flagged
