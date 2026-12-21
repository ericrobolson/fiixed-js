// Run with qjs --allow-host so the benchmark can measure elapsed time.
function bench(name, step) {
    let result = 0;
    const start = performance.now();
    for (let i = 0; i < 100000; i++) result += step(i);
    const elapsed = performance.now() - start;
    if (!elapsed) throw Error("benchmark requires --allow-host");
    print(name, elapsed.toFixed(2), "ms per 100000 iterations, checksum", result);
}
bench("arithmetic", i => ((i * 0.3) + 1) / 60);
bench("trig", i => Math.sin(i / 60) + Math.cos(i / 60));
bench("fractional power", i => Math.pow(1 + (i % 10), 1.25));
let x = 0, y = 0;
bench("movement", i => {
    x += Math.cos(i / 60) / 60;
    y += Math.sin(i / 60) / 60;
    return Math.hypot(x, y);
});
bench("collision", i => {
    const dx = (i % 23) - x, dy = (i % 17) - y;
    return dx * dx + dy * dy <= 16 ? 1 : 0;
});
