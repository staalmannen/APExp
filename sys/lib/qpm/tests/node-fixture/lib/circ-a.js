exports.early = "A";
const b = require("./circ-b");
exports.both = b.seenEarly + "+" + b.own;
