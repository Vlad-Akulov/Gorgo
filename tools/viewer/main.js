import * as THREE from "three";
import { OrbitControls } from "three/examples/jsm/controls/OrbitControls.js";
import { GLTFLoader } from "three/examples/jsm/loaders/GLTFLoader.js";

const manifest = window.GORGO_MANIFEST, blobs = window.GORGO_MODELS;
let bin = null; // split mode: one models.bin plus window.GORGO_INDEX {entity: [offset, length]}
async function modelBuffer(name) {
  if (blobs) return b64(blobs[name]);
  bin = bin || b64(await (await fetch("models.txt")).text()); // base64 text: hosts that only serve text files
  const [o, l] = window.GORGO_INDEX[name];
  return bin.slice(o, o + l);
}
const $ = (id) => document.getElementById(id);
const renderer = new THREE.WebGLRenderer({ antialias: true });
renderer.setPixelRatio(devicePixelRatio);
$("view").appendChild(renderer.domElement);
const scene = new THREE.Scene();
scene.background = new THREE.Color(0x2b3328);
scene.add(new THREE.HemisphereLight(0xffffff, 0x445533, 1.1));
const sun = new THREE.DirectionalLight(0xffffff, 2.2);
sun.position.set(6, 10, 8); scene.add(sun);
const grid = new THREE.GridHelper(40, 40, 0x889977, 0x55604f); scene.add(grid);
const cam = new THREE.PerspectiveCamera(40, 1, 0.1, 500);
const ctl = new OrbitControls(cam, renderer.domElement);
ctl.enableDamping = true;
// 1.8 m human reference
const human = new THREE.Mesh(new THREE.CapsuleGeometry(0.25, 1.3, 4, 8), new THREE.MeshStandardMaterial({ color: 0xdddddd }));
human.position.set(0, 0.9, 0); scene.add(human);


// ---- procedural motion: port of client/scripts/fps/monster_anim.gd ----
const BEHAVIOR = window.GORGO_BEHAVIOR || {};
const STATES = ["idle", "walk", "chase", "attack", "stagger", "dead"];
const GAITS = ["biped", "quadruped", "serpent", "winged", "hover", "stationary", "multi_headed", "swimmer"];
const STRIKE_S = 0.12, RECOIL_S = 0.35, STAGGER_S = 0.45, DEATH_S = 1.2, TAU = Math.PI * 2;
const clampf = (x, a, b) => Math.min(Math.max(x, a), b), lerpf = (a, b, t) => a + (b - a) * t;
const ease = (x) => { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); };
function behaviorOf(name) {
  const b = BEHAVIOR[name] || {}, sp = b.speed_mps || {}, at = b.attack || {};
  return { known: !!BEHAVIOR[name], gait: GAITS.includes(b.gait) ? b.gait : "biped", patrol: sp.patrol ?? 1.5, chase: sp.chase ?? 4,
    windup: at.windup_s ?? 0.5, cooldown: at.cooldown_s ?? 2 };
}
class MonsterAnim {
  constructor(pivot, box, gait, sizeM, windup) {
    this.pivot = pivot; this.gait = gait; this.h = Math.max(sizeM, 0.1); this.windup = Math.max(windup, 0.05);
    this.phase = 0; this.state = "idle"; this.speed = 0;
    this.t = 0; this.walk = 0; this.chase = 0; this.atk = -1; this.stg = -1; this.dead = 0; this.topple = true;
    this.corners = [];
    for (let i = 0; i < 8; i++) this.corners.push(new THREE.Vector3(i & 1 ? box.max.x : box.min.x, i & 2 ? box.max.y : box.min.y, i & 4 ? box.max.z : box.min.z));
    this.tmp = new THREE.Vector3(); this.q = new THREE.Quaternion(); this.e = new THREE.Euler(0, 0, 0, "YXZ");
    this.m = new THREE.Matrix4(); this.lin = new THREE.Matrix4();
    this.tick(0);
  }
  setState(s, speed) {
    this.speed = Math.max(speed || 0, 0);
    if (s === this.state) return;
    const prev = this.state; this.state = s;
    if (prev === "dead") return;
    if (s === "attack") this.atk = 0; else if (s === "stagger") this.stg = 0; else if (s === "dead") this.dead = 0;
  }
  triggerAttack() { if (this.state !== "dead") { this.state = "attack"; this.atk = 0; } }
  attackDuration() { return this.windup + STRIKE_S + RECOIL_S; }
  tick(dt) {
    if (this.state === "dead") {
      this.dead = Math.min(this.dead + dt, DEATH_S);
      if (this.dead < DEATH_S) this.t += dt;
    } else {
      this.t += dt;
      const wt = this.state === "walk" || this.state === "chase" ? 1 : 0, ct = this.state === "chase" ? 1 : 0;
      const k = Math.min(dt * 5, 1);
      this.walk += (wt - this.walk) * k; this.chase += (ct - this.chase) * k;
      if (this.atk >= 0) { this.atk += dt; if (this.atk > this.attackDuration()) this.atk = -1; }
      if (this.stg >= 0) { this.stg += dt; if (this.stg > STAGGER_S) this.stg = -1; }
    }
    this.apply();
  }
  strideHz() {
    const len = this.h * (this.gait === "quadruped" ? 0.9 : 0.7);
    return this.speed > 0 ? clampf(this.speed / len, 0.25, 3) : 1.2 / Math.sqrt(this.h);
  }
  apply() {
    const h = this.h, t = this.t + this.phase, w = this.walk, run = 1 + 0.5 * this.chase, dead = this.state === "dead";
    let px = 0, py = 0, pz = 0, rx = 0, ry = 0, rz = 0, sx = 1, sy = 1, sz = 1;
    const breathHz = clampf(0.45 / Math.sqrt(h), 0.12, 0.6);
    const breath = 0.5 + 0.5 * Math.sin(TAU * breathHz * t), bamp = 0.012 * (1 - 0.7 * w);
    sy += bamp * breath; sx += bamp * 0.4 * breath;
    if (dead) { sx = sy = sz = 1; }
    const f = this.strideHz(), ph = TAU * f * t;
    switch (this.gait) {
      case "biped": case "multi_headed":
        py += Math.abs(Math.sin(ph * 0.5)) * 0.03 * h * w * run;
        rz += Math.sin(ph * 0.5) * 0.05 * w * run;
        rx -= 0.10 * this.chase * w;
        if (this.gait === "multi_headed") ry += Math.sin(TAU * 0.35 * t / Math.sqrt(h) * 2) * 0.06 * (0.4 + w);
        break;
      case "quadruped":
        py += Math.abs(Math.sin(ph * 0.5)) * 0.02 * h * w * run;
        rx += Math.sin(ph) * 0.04 * w * run;
        rz += Math.sin(ph * 0.5) * 0.02 * w;
        rx -= 0.06 * this.chase * w;
        break;
      case "serpent": case "swimmer": {
        const amp = this.gait === "serpent" ? 1 : 0.8;
        const sh = TAU * Math.max(f, 0.5 / Math.sqrt(h)) * t, a = lerpf(0.35, 1, w) * amp;
        ry += Math.sin(sh) * 0.12 * a;
        px += Math.sin(sh + Math.PI * 0.5) * 0.04 * h * a;
        if (this.gait === "swimmer") { rx += Math.sin(sh * 0.5) * 0.04 * a; py += (0.5 + 0.5 * Math.sin(sh * 0.5)) * 0.03 * h; }
        break;
      }
      case "winged": {
        const fl = clampf(3 / Math.sqrt(h), 0.6, 4) * (1 + 0.3 * this.chase), fp = TAU * fl * t;
        py += 0.08 * h + Math.sin(fp) * 0.04 * h;
        rz += Math.sin(fp * 0.5) * 0.08;
        rx -= 0.12 * this.chase * w;
        break;
      }
      case "hover": {
        const hp = TAU * 0.6 / Math.sqrt(h) * t;
        py += 0.10 * h + Math.sin(hp) * 0.03 * h;
        rz += Math.sin(hp * 0.7) * 0.04;
        rx += Math.sin(hp * 0.5) * 0.03 - 0.08 * this.chase * w;
        break;
      }
      case "stationary": rz += Math.sin(TAU * breathHz * 0.5 * t) * 0.01; break;
    }
    if (this.atk >= 0 && !dead) {
      const a = this.atk; let surge, lean;
      if (a < this.windup) { lean = ease(a / this.windup); surge = -0.04 * lean; }
      else if (a < this.windup + STRIKE_S) { const u = (a - this.windup) / STRIKE_S; lean = 1 - u * 2; surge = lerpf(-0.04, 1, ease(u)); }
      else { const u = clampf((a - this.windup - STRIKE_S) / RECOIL_S, 0, 1); lean = -1 * (1 - ease(u)); surge = 1 - ease(u); }
      rx += lean * 0.22; pz -= surge * 0.35 * h;
    }
    if (this.stg >= 0 && !dead) {
      const d = 1 - this.stg / STAGGER_S;
      rx += 0.25 * d * d; rz += Math.sin(this.stg * 55) * 0.07 * d; pz += 0.06 * h * d;
    }
    if (dead) {
      const p = ease(clampf(this.dead / DEATH_S, 0, 1));
      if (this.topple) rz += p * Math.PI * 0.5; else rx += p * Math.PI * 0.5;
      pz += 0.02 * h * p; py = 0;
    }
    this.e.set(rx, ry, rz, "YXZ"); this.q.setFromEuler(this.e);
    this.lin.compose(this.tmp.set(0, 0, 0), this.q, new THREE.Vector3(sx, sy, sz));
    let minY = 0;
    for (const c of this.corners) minY = Math.min(minY, this.tmp.copy(c).applyMatrix4(this.lin).y);
    py = Math.max(py, -minY);
    this.lin.setPosition(px, py, pz);
    this.pivot.matrix.copy(this.lin); this.pivot.matrixWorldNeedsUpdate = true;
  }
}

let spin = new THREE.Group(), pivot = new THREE.Group(), anim = null, motion = false, savedAuto = true, atkClock = 0, lastT = performance.now(), beh = behaviorOf("");
pivot.matrixAutoUpdate = false; spin.add(pivot); scene.add(spin);
let cur = null, curName = "", auto = true, wire = false, sizeLoaded;
const loader = new GLTFLoader();
function b64(s) { const b = atob(s), u = new Uint8Array(b.length); for (let i = 0; i < b.length; i++) u[i] = b.charCodeAt(i); return u.buffer; }
async function show(name) {
  curName = name;
  document.querySelectorAll("#list button").forEach((x) => x.classList.toggle("on", x.dataset.n === name));
  const row = manifest.find((r) => r.entity === name);
  loader.parse(await modelBuffer(name), "", (g) => {
    if (cur) pivot.remove(cur);
    cur = g.scene; pivot.add(cur); spin.rotation.y = 0; pivot.matrix.identity();
    cur.traverse((o) => { if (o.isMesh) o.material.wireframe = wire; });
    const box = new THREE.Box3().setFromObject(cur), size = box.getSize(new THREE.Vector3());
    const r = Math.max(size.x, size.y, size.z, 1.8);
    human.position.x = -(Math.max(size.x, size.z) / 2 + 1.2);
    ctl.target.set(0, size.y / 2, 0);
    cam.position.set(-r * 1.1, size.y * 0.6 + r * 0.35, -r * 1.5); // from the front (-Z)
    cam.near = r / 100; cam.far = r * 50; cam.updateProjectionMatrix();
    beh = behaviorOf(name);
    anim = new MonsterAnim(pivot, box, beh.gait, size.y, beh.windup);
    applyState(); atkClock = 0;
    $("info").innerHTML = `<b>${name}</b><br>gait: ${beh.gait}${beh.known ? ` &middot; patrol ${beh.patrol} / chase ${beh.chase} m/s` : " (default)"}<br>${row.faction} &middot; ${row.triangles} tris &middot; ${size.y.toFixed(1)} m tall &middot; ${size.x.toFixed(1)} x ${size.z.toFixed(1)} m<br><i>${row.role}</i>`;
  });
}
// sidebar grouped by faction
const groups = {};
manifest.forEach((r) => (groups[r.faction] = groups[r.faction] || []).push(r.entity));
const order = Object.keys(groups).sort((a, b) => (a === "neutral" ? -1 : b === "neutral" ? 1 : a.localeCompare(b)));
$("q").oninput = () => { const q = $("q").value.toLowerCase(); document.querySelectorAll("#list button").forEach((b) => (b.style.display = b.dataset.n.includes(q) ? "" : "none")); };
order.forEach((f) => {
  const h = document.createElement("h3"); h.textContent = f + " (" + groups[f].length + ")"; $("list").appendChild(h);
  groups[f].forEach((n) => { const b = document.createElement("button"); b.textContent = n; b.dataset.n = n; b.onclick = () => show(n); $("list").appendChild(b); });
});
function applyState() {
  if (!anim) return;
  const st = $("state").value;
  anim.setState(st, st === "walk" ? beh.patrol : st === "chase" ? beh.chase : 0);
  atkClock = 0;
}
$("state").onchange = applyState;
$("motion").onchange = (e) => {
  motion = e.target.checked;
  if (motion) { savedAuto = auto; auto = false; $("auto").checked = false; }
  else { auto = savedAuto; $("auto").checked = auto; pivot.matrix.identity(); pivot.matrixWorldNeedsUpdate = true; }
};
$("auto").onchange = (e) => (auto = e.target.checked);
$("wire").onchange = (e) => { wire = e.target.checked; cur && cur.traverse((o) => o.isMesh && (o.material.wireframe = wire)); };
document.addEventListener("keydown", (e) => {
  const names = [...document.querySelectorAll("#list button")].filter((b) => b.style.display !== "none").map((b) => b.dataset.n);
  const i = names.indexOf(curName);
  if (e.key === "ArrowDown" || e.key === "ArrowRight") show(names[(i + 1) % names.length]);
  if (e.key === "ArrowUp" || e.key === "ArrowLeft") show(names[(i - 1 + names.length) % names.length]);
});
function resize() { const w = $("view").clientWidth, h = $("view").clientHeight; renderer.setSize(w, h); cam.aspect = w / h; cam.updateProjectionMatrix(); }
addEventListener("resize", resize); resize();
(function loop() {
  requestAnimationFrame(loop);
  const now = performance.now(), dt = Math.min((now - lastT) / 1000, 0.1); lastT = now;
  if (auto && cur) spin.rotation.y += 0.008;
  if (motion && anim) {
    if (anim.state === "attack") { atkClock += dt; if (atkClock >= Math.max(beh.cooldown, anim.attackDuration())) { atkClock = 0; anim.triggerAttack(); } }
    anim.tick(dt);
  } ctl.update(); renderer.render(scene, cam); })();
show(order[0] === "neutral" ? "talos" : groups[order[0]][0]);
