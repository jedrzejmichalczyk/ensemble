// Plays the page in Chromium for a moment: does it draw, does it save, and is the save still there after the page was closed?
//   node web/check.cjs build-web/ensemble.html picture.png       needs playwright, but no graphics card
const { chromium } = require("playwright");
const { pathToFileURL } = require("url"), { resolve } = require("path");

const page_ = pathToFileURL(resolve(process.argv[2])).href, picture = process.argv[3];
const save = "/storage/ensemble/valley.save";
const software = ["--enable-unsafe-webgpu", "--ignore-gpu-blocklist", "--use-webgpu-adapter=swiftshader", "--use-angle=swiftshader",
                  "--enable-features=Vulkan", "--use-vulkan=swiftshader"];
const started = Date.now(), wrong = [];
const tell = (text) => console.log(((Date.now() - started) / 1000).toFixed(1).padStart(5) + " s  " + text);
const expect = (ok, text) => { tell((ok ? "ok      " : "WRONG   ") + text); if (!ok) wrong.push(text); };

// How many bytes of a file the browser has put away.
const stored = (name) => new Promise((done) => {
    const open = indexedDB.open("/storage");
    open.onerror = () => done(0);
    open.onsuccess = () => {
        const db = open.result;
        if (!db.objectStoreNames.contains("FILE_DATA")) return db.close(), done(0);
        const get = db.transaction("FILE_DATA").objectStore("FILE_DATA").get(name);
        get.onsuccess = () => { db.close(); done(get.result?.contents.length ?? 0); };
    };
});

(async () => {
    const browser = await chromium.launch({ args: software });
    const page = await browser.newPage({ viewport: { width: 640, height: 360 } });
    let asked = 0;
    page.on("dialog", (d) => { asked += d.type() === "beforeunload"; d.accept(); });
    page.on("pageerror", (e) => expect(false, "error in the page: " + e.message));
    page.on("console", (m) => {
        tell("        " + m.text().slice(0, 300));
        if (m.type() === "error" || /cannot read|validation|invalid/i.test(m.text())) wrong.push(m.text());
    });
    const frames = () => page.waitForFunction(() => /fps/.test(document.title) || /stopped|crashed|browser|card/.test(document.querySelector("main p").textContent), null, { timeout: 90000 })
        .then(async () => expect(/fps/.test(await page.title()), "it draws: " + (await page.title()) + " " + (await page.textContent("main p"))));

    await page.goto(page_ + "?--seed=1&--no-sound");
    await frames();
    await page.mouse.move(320, 180);            // away from the edge, where the view would slide
    await page.waitForTimeout(2000);
    const shot = await page.screenshot({ path: picture, timeout: 120000 });      // without a graphics card a single frame can take seconds
    expect(shot.length > 100000, `the picture is not empty: ${shot.length} bytes`);

    await page.keyboard.press("F5", { delay: 500 });
    let kept = 0;
    for (const until = Date.now() + 30000; !kept && Date.now() < until; await page.waitForTimeout(500)) kept = await page.evaluate(stored, save);
    expect(kept > 1000, `F5 saves for good: ${kept} bytes`);

    await page.goto(page_ + "?--no-sound&--load=" + save);
    expect(asked === 1, "it asks before the page closes");
    await frames();
    expect(!wrong.length, "nothing complained");
    await browser.close();
    process.exit(wrong.length ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
