// The QuickJS Node layer's entry point:
//
//   qjs --std -m bin/node-qjs.js script.js [args...]
//   qjs --std -m bin/node-qjs.js -e 'code' [args...]
//
// Runs a CommonJS program with require(), process, Buffer, console and
// the built-ins in node/ -- enough for the plain-JavaScript packages on
// npm, not a Node replacement: no network, no streams, no ES-module
// packages from require, and the async fs is the sync one deferred.
import * as std from "std";
import { installGlobals, runMain, runEval, builtinModules } from "../node/runtime-qjs.js";

const argv = scriptArgs.slice(1);
installGlobals();

if (argv.length === 0 || argv[0] === "-h" || argv[0] === "--help") {
  std.out.puts("usage: node-qjs script.js [args...]\n       node-qjs -e 'code' [args...]\n" +
    "       node-qjs --builtins\n");
  std.exit(argv.length === 0 ? 1 : 0);
} else if (argv[0] === "-v" || argv[0] === "--version") {
  // the version process.version reports, so a script comparing the two agrees
  std.out.puts(process.version + "\n");
  std.exit(0);
} else if (argv[0] === "--builtins") {
  std.out.puts(builtinModules.join("\n") + "\n");
  std.exit(0);
} else if (argv[0] === "-e" || argv[0] === "--eval" || argv[0] === "-p" || argv[0] === "--print") {
  const code = argv[0].startsWith("-p") || argv[0] === "--print"
    ? "console.log(eval(" + JSON.stringify(argv[1] || "") + "))" : (argv[1] || "");
  // like node, a `--' straight after the code ends node's options and is dropped
  const rest = argv.slice(2);
  runEval(code, rest[0] === "--" ? rest.slice(1) : rest);
} else {
  runMain(argv[0], argv.slice(1));
}
