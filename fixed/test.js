function check(v, name) {
    if (!v) throw Error(name);
}
const u = 1 / 65536;
check(Number.EPSILON === u, "resolution");
check(u / 2 === 0 && (3*u)/2 === 2*u && -3*u*0.5 === -2*u, "ties");
check(0.1 + 0.2 === 0.3, "decimal");
check(1e20 === Infinity && -1e20 === -Infinity, "overflow");
const hi = Number("140737488355327.9999847412109375");
check(hi + u === Infinity && hi - (hi-u) === u, "max");
check(hi > hi-u && hi !== hi-u && Number(String(hi)) === hi, "exact");
check(JSON.parse(JSON.stringify([hi]))[0] === hi, "json");
check(hi % 1 === 1-u && -5.5 % 2 === -1.5, "remainder");
check(new Set([hi,hi-u,0,-0,NaN,NaN]).size === 4, "keys");
check(Object.is(-u/2,-0) && Object.is(0/-1,-0), "signed zero");
check(Number.isNaN(0/0) && 1/-0 === -Infinity, "special");
check((0xffffffff >>> 0) === 4294967295 && (hi|0) === -1, "bitwise");
check(2 ** 10 === 1024 && Math.pow(4,0.5) === 2, "power");
check(Math.abs(Math.sin(Math.PI/2)-1)<=u && Math.cos(0)===1, "trig");
check(Math.sqrt(2) === 92682*u && Math.log2(8)===3, "math");
check(1n + 2n === 3n && 100000000000001n > 100000000000000, "bigint");
check(Date.now() === 0 && new Date().getTimezoneOffset() === 0, "time");
check(Math.random() === 18404*u, "seed");
check(!Number.isSafeInteger(hi-1) && hi < 140737488355328n, "large comparisons");
let throws = false;
try { BigInt(hi); } catch(e) { throws = e instanceof RangeError; }
check(throws, "BigInt fraction");
check(Math.sumPrecise([hi,hi,-hi]) === hi, "precise sum");
check(hi.toFixed(6) === "140737488355327.999985", "toFixed");
check(-140737488355328 === Number("-140737488355328"), "min literal");
const f = 2**46 + 2**22 + u;
const view = new DataView(new ArrayBuffer(8));
view.setFloat32(0,f);
check(Math.fround(f) === new Float32Array([f])[0] && view.getFloat32(0) === Math.fround(f), "single rounding");
check(typeof WeakRef === "undefined" && typeof gc === "undefined" &&
      typeof Atomics === "undefined" && typeof SharedArrayBuffer === "undefined", "host restrictions");
const stored = new Float64Array(1);
new DataView(stored.buffer).setBigUint64(0, 0x3fb999999999999an, true);
check(stored.includes(stored[0]) && stored.indexOf(stored[0]) === 0, "binary search");
check(hi.toString(16) === "7fffffffffff.ffff" && (-u).toString(2) === "-0.0000000000000001", "radix");
check(new Uint8ClampedArray([1.5,2.5,NaN,-Infinity,Infinity]).join() === "2,2,0,0,255", "clamped");
check(hi.toPrecision(20) === "140737488355327.99998", "precision");
check((0.25).toExponential(2) === "2.50e-1", "scientific");
check(1/Math.sign(-0) === -Infinity && Number.isNaN(Infinity-Infinity), "special tags");
