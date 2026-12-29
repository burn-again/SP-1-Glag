// the page's own two engines: what they export; v23 untouched there and natively the same sound (build/same_n, t/same_n.c)
const fs = require("fs"), H = (f) => new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(__dirname + "/../build/" + f)), {}).exports;
const l = H("l.wasm"), q = H("q.wasm"); console.log(Object.keys(l).join(" ")); console.log(Object.keys(q).join(" "));
