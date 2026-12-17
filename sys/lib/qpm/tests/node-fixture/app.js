// Fixture for the QuickJS Node layer: every line it prints must be the
// same under real Node (expected.txt was made with it) and under
// `qjs --std -m bin/node-qjs.js tests/node-fixture/app.js a b`.
const path = require("path");
const lines = [];
const p = (k, v) => lines.push(k + " " + JSON.stringify(v));
p("argv", process.argv.slice(2));
p("relative", require("./lib/a").name);
p("relative-noext", require("./lib/a.js") === require("./lib/a"));
p("json", require("./lib/data.json").n);
p("main", require("pkg-main").who);
p("main-nested-dep", require("pkg-main").inner);
p("index", require("pkg-index"));
p("exports-dot", require("pkg-exports").which);
p("exports-sub", require("pkg-exports/sub").which);
p("exports-pattern", require("pkg-exports/feat/x").which);
let blocked = "no error";
try { require("pkg-exports/dist/secret.js"); } catch (e) { blocked = e.code; }
p("exports-blocked", blocked);
p("scoped", require("@scope/s"));
p("circular", require("./lib/circ-a").both);
p("dirname", path.relative(__dirname, require("./lib/a").dir));
p("filename", path.basename(__filename));
p("main-is-module", require.main === module);
p("resolve", path.relative(__dirname, require.resolve("pkg-main")));
let missing = "";
try { require("no-such-pkg"); } catch (e) { missing = e.code; }
p("missing", missing);
p("builtin-prefix", require("node:path") === require("path"));
p("this-is-exports", this === module.exports);
for (const l of lines) console.log(l);
