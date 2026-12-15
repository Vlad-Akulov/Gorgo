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

let cur = null, curName = "", auto = true, wire = false, sizeLoaded;
const loader = new GLTFLoader();
function b64(s) { const b = atob(s), u = new Uint8Array(b.length); for (let i = 0; i < b.length; i++) u[i] = b.charCodeAt(i); return u.buffer; }
async function show(name) {
  curName = name;
  document.querySelectorAll("#list button").forEach((x) => x.classList.toggle("on", x.dataset.n === name));
  const row = manifest.find((r) => r.entity === name);
  loader.parse(await modelBuffer(name), "", (g) => {
    if (cur) scene.remove(cur);
    cur = g.scene; scene.add(cur);
    cur.traverse((o) => { if (o.isMesh) o.material.wireframe = wire; });
    const box = new THREE.Box3().setFromObject(cur), size = box.getSize(new THREE.Vector3());
    const r = Math.max(size.x, size.y, size.z, 1.8);
    human.position.x = -(Math.max(size.x, size.z) / 2 + 1.2);
    ctl.target.set(0, size.y / 2, 0);
    cam.position.set(-r * 1.1, size.y * 0.6 + r * 0.35, -r * 1.5); // from the front (-Z)
    cam.near = r / 100; cam.far = r * 50; cam.updateProjectionMatrix();
    $("info").innerHTML = `<b>${name}</b><br>${row.faction} &middot; ${row.triangles} tris &middot; ${size.y.toFixed(1)} m tall &middot; ${size.x.toFixed(1)} x ${size.z.toFixed(1)} m<br><i>${row.role}</i>`;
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
(function loop() { requestAnimationFrame(loop); if (auto && cur) cur.rotation.y += 0.008; ctl.update(); renderer.render(scene, cam); })();
show(order[0] === "neutral" ? "talos" : groups[order[0]][0]);
