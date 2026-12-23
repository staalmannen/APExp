// urlget-probe.js -- why does std.urlGet answer "HTTP undefined"?
//
//   qjs --std tests/urlget-probe.js [url]
//
// A PROBE, not a test: it reports, it asserts nothing. std.urlGet with
// {full:true} leaves `status` undefined exactly when it could not parse
// curl's output -- the first line never arrived, or the blank line ending
// the headers never did. So this runs the SAME curl command urlGet runs,
// through std.popen, and shows what actually came back, with \r visible.
//
// What each answer means:
//   P2 bytes 0            curl printed nothing: not found, or died early
//                          (P3 shows its stderr)
//   P2 no CRLF CRLF       the header block never ended the way urlGet
//                          expects (bare \n line endings?)
//   P2 looks right but P1 still has no status
//                          the bug is in urlGet/popen on this machine

import * as std from "std";

const url = scriptArgs[1] || "https://registry.npmjs.org/left-pad";
const cmd = "curl -s -i -- '" + url + "'";

function show(label, v) {
  std.out.puts(label + " " + v + "\n");
  std.out.flush();
}

function head(s, n) {
  return JSON.stringify(s.length > n ? s.slice(0, n) + "..." : s);
}

show("probe:", "urlget-probe starting, url " + url);
show("P0 PATH", JSON.stringify(std.getenv("PATH")));

// P1: what urlGet itself returns
let r;
try {
  r = std.urlGet(url, { binary: true, full: true });
  show("P1 typeof", typeof r);
  if (r && typeof r === "object") {
    show("P1 keys", JSON.stringify(Object.keys(r)));
    show("P1 status", String(r.status));
    show("P1 response", r.response === null ? "null"
      : r.response instanceof ArrayBuffer ? "ArrayBuffer " + r.response.byteLength
      : typeof r.response);
    show("P1 headers", r.responseHeaders === undefined ? "undefined"
      : head(String(r.responseHeaders), 120));
  }
} catch (e) {
  show("P1 threw", String(e));
}

// P2: the same command through popen, raw
const f = std.popen(cmd, "r");
if (!f) {
  show("P2", "popen returned null");
} else {
  const s = f.readAsString();
  const st = f.close();
  show("P2 close", String(st));
  show("P2 bytes", String(s.length));
  show("P2 first 3 lines", head(s.split("\n").slice(0, 3).join("\n"), 200));
  const crlf = s.indexOf("\r\n\r\n");
  const lf = s.indexOf("\n\n");
  show("P2 CRLF CRLF at", String(crlf));
  show("P2 LF LF at", String(lf));
  show("P2 CR count", String(s.split("\r").length - 1));
}

// P3: curl's own stderr, and which curl answers
for (const c of ["curl --version",
                 "curl -sS -o /dev/null -w 'code=%{http_code}\\n' -- '" + url + "' 2>&1"]) {
  const g = std.popen(c, "r");
  if (!g) { show("P3", "popen null for " + c); continue; }
  const out = g.readAsString();
  g.close();
  show("P3 [" + c.slice(0, 20) + "]", head(out, 200));
}

show("probe:", "done");
