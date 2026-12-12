// Run the real page's event handlers with a small stand-in for the browser.
// No radio or external packages. Pass a second garage's app.js to check it too.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");

async function run(file) {
  const handlers = {}, nodes = new Map(), posts = [];
  const noop = () => {};
  const element = () => ({
    style: {}, dataset: {}, classList: { toggle: noop, remove: noop },
    append: noop, insertAdjacentHTML: noop, addEventListener: noop
  });
  const document = {
    head: element(), body: element(), documentElement: element(), createElement: element,
    querySelector: () => null,
    getElementById(id) {
      if (!nodes.has(id)) nodes.set(id, element());
      return nodes.get(id);
    },
    addEventListener: (ev, fn) => { handlers[ev] = fn; }
  };
  const page = vm.createContext({
    document, URLSearchParams, location: { search: "" }, matchMedia: element,
    setInterval: noop, clearInterval: noop, setTimeout: noop, clearTimeout: noop, addEventListener: noop,
    fetch: async (url, opts) => {
      if (url === "/control-key") {
        assert.equal(opts.cache, "no-store");
        return { ok: true, text: () => "a".repeat(32) };
      }
      posts.push([decodeURIComponent(url), opts.method, opts.headers["X-Garage"]]);
      return { ok: true };
    }
  });
  const src = fs.readFileSync(file, "utf8");
  const boot = src.lastIndexOf("glyphs(); model(); route();");
  assert(boot > 0);
  vm.runInContext(src.slice(0, boot) + `
    paint = () => {};
    link = "live";
    function put(id, value) { onMessage("state", JSON.stringify({ id, value })); }
    for (const id of [VOICE, MICSW, OPEN, RUNNING, PACK]) put(id, false);
    put(ESTATE, "empty"); put(LAT, 51); put(LON, 20);
  `, page, { filename: file });
  const check = code => vm.runInContext(code, page);
  const click = act => handlers.click({ target: { closest: () => ({ dataset: { act } }) } });
  const message = () => document.getElementById("message").textContent;
  const sent = async path => {
    await new Promise(resolve => setImmediate(resolve));
    assert.deepEqual(posts.splice(0), [[path, "POST", "a".repeat(32)]]);
  };
  assert.match(check("voice()"), /Microphone is off/);
  assert.match(check("voice()"), /Hold both pads/);
  assert.match(check("engine()"), /Microphone is off/);
  assert.match(check('put(ESTATE, "saved"); engine()'), /Microphone is off/);
  assert.match(check("workshop()"), /Workshop locked/);
  assert.match(check("workshop()"), /Clear location/);
  const locked = ["setting", "apply", "testReview", "run", "placeReview", "applyPlace", "clearPlace", "micsw", "acceptPack"];
  if (check("typeof MESSAGES !== 'undefined'")) {
    check("put(MESSAGES, false)");
    locked.push("messages");
  }
  for (const action of locked) {
    click(action);
    assert.equal(message(), check("LOCKED"), action);
  }
  for (const action of ["record", "measure", "voice"]) {
    click(action);
    assert.match(message(), /Microphone is off/, action);
  }
  click("openBoth");
  await sent("/button/Open everything/press");
  check("put(MICSW, true); put(RUNNING, true)");
  assert.match(check("voice()"), /Microphone is on/);
  click("voice");
  assert.equal(message(), check("LOCKED"));
  click("micsw");
  await sent("/switch/Microphone/turn_off");
  check("put(MICSW, false); put(RUNNING, false); put(OPEN, true)");
  assert.match(check("workshop()"), /Workshop unlocked/);
  assert.match(check("workshop()"), /code under OPEN on the eyes or in the USB serial log/);
  click("micsw");
  await sent("/switch/Microphone/turn_on");
  click("acceptPack");
  await sent("/switch/Songs: accept a new pack/turn_on");
  click("clearPlace");
  await sent("/button/Weather: clear location/press");
  check("put(LAT, 0); put(LON, 0)");
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(message(), "Location cleared.");
  check("put(OPEN, false)");
  assert.equal(message(), check("LOCKED"));
  assert.equal(await check('controlKey = Promise.resolve("bad key"); T.post("/test")'), false);
  assert.equal(check("controlKey"), null);
  assert.equal(posts.length, 0);
  console.log(file, "control page passed.");
}

(async () => {
  for (const path of ["web/app.js", ...process.argv.slice(2)]) await run(path);
})().catch(err => { console.error(err); process.exitCode = 1; });
