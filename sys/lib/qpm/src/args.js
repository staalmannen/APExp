// Command-line argument parsing for qpm.
//
// Kept apart from cli.js so it can be imported (and tested) on any engine:
// cli.js wires in a host adapter, and importing the Node one pulls in
// node:http and friends.

/**
 * Parse argv into { command, args, flags }.
 * @param {string[]} argv
 */
export function parseArgs(argv) {
  const flags = {
    dir: null,
    registry: null,
    dev: false,
    saveDev: false,
    json: false,
    help: false,
    ifPresent: false,
    silent: false,
    rest: []
  };
  const positional = [];
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (a === "--") {
      // everything after `--' belongs to the script (`qpm run x -- args')
      flags.rest = argv.slice(i + 1);
      break;
    } else if (a === "--if-present") {
      flags.ifPresent = true;
    } else if (a === "--silent" || a === "-s") {
      flags.silent = true;
    } else if (a === "--dir" || a === "-C") {
      flags.dir = argv[++i];
    } else if (a === "--registry") {
      flags.registry = argv[++i];
    } else if (a === "--dev") {
      flags.dev = true;
    } else if (a === "-D" || a === "--save-dev") {
      flags.saveDev = true;
    } else if (a === "-S" || a === "--save" || a === "--save-prod" || a === "-P") {
      // npm's default; accepted so that typed npm habits work
    } else if (a === "-g" || a === "--global") {
      throw new Error("Global installs are not supported; install into a project directory");
    } else if (a === "--json") {
      flags.json = true;
    } else if (a === "--help" || a === "-h") {
      flags.help = true;
    } else if (a.startsWith("-")) {
      throw new Error("Unknown option: " + a);
    } else {
      positional.push(a);
    }
  }
  const command = positional[0] || "help";
  const args = positional.slice(1);
  return { command, args, flags };
}
