const HOST = location.hostname || "192.168.4.1";
const $ = (id) => document.getElementById(id);

let ws = null;
let fuente = "web";
let videoOn = false;
let ultimoTel = 0;
let pingT0 = 0, pingId = 0;

function log(m) {
  const l = $("log");
  const t = new Date().toLocaleTimeString();
  l.textContent += `[${t}] ${m}\n`;
  if (l.textContent.length > 20000) l.textContent = l.textContent.slice(-15000);
  l.scrollTop = l.scrollHeight;
}

function enviar(m) {
  if (ws && ws.readyState === 1) ws.send(m);
}

function conectar() {
  ws = new WebSocket(`ws://${HOST}/ws`);
  ws.onopen = () => {
    $("conexion").textContent = "conectado";
    $("conexion").className = "pill ok";
    log("WebSocket conectado");
  };
  ws.onclose = () => {
    $("conexion").textContent = "desconectado";
    $("conexion").className = "pill mal";
    setTimeout(conectar, 1500);
  };
  ws.onmessage = (e) => {
    let d;
    try { d = JSON.parse(e.data); } catch { return; }
    if (d.ev === "tel") telemetria(d);
    else if (d.ev === "log") log(d.m);
    else if (d.ev === "t") $("lat").textContent = `${Math.round(performance.now() - d.v)} ms`;
    else if (d.ev === "pong" && d.id === pingId) {
      const rtt = Math.round(performance.now() - pingT0);
      $("pingRes").textContent = `PC → S3 → guante → S3 → PC: ${rtt} ms`;
      log(`Ping de 3 nodos OK en ${rtt} ms`);
      pingId = 0;
    } else if (d.ev === "hola") {
      log(`S3 ${d.mac} · cámara ${d.cam} · canal ${d.canal} · PSRAM ${(d.psram / 1048576).toFixed(1)} MB`);
    }
  };
}

function clase(el, ok) {
  el.classList.toggle("ok", !!ok);
}

function telemetria(d) {
  ultimoTel = Date.now();

  clase($("nPc"), true);
  clase($("ePcS3"), true);
  clase($("nS3"), true);
  clase($("eS3G"), d.g.link);
  clase($("nG"), d.g.link);
  $("s3info").textContent = `up ${d.up}s`;
  $("gInfo").textContent = d.g.link ? `${d.g.pps} pkt/s · ${d.g.rssi} dBm` : "sin enlace";

  $("camInfo").textContent = d.cam.ok ? `${d.cam.mod} · ${d.cam.fps.toFixed(1)} fps` : "cámara no detectada";

  $("motInfo").textContent = d.mot.src === "guante" ? "manda el guante" : d.mot.seq >= 0 ? "secuencia" : "manda la web";
  barra($("bA"), d.mot.a);
  barra($("bB"), d.mot.b);
  marcarFuente(d.mot.src);

  const g = d.g;
  $("gEstado").textContent = g.link ? `enlazado · seq ${g.seq}` : g.edad < 99999 ? `perdido hace ${(g.edad / 1000).toFixed(1)} s` : "nunca visto";
  for (let i = 0; i < 4; i++) $("d" + i).classList.toggle("on", !!(g.dedos & (1 << i)));
  $("gAv").textContent = g.avance ? "AVANCE" : "FRENO";
  $("gVel").textContent = g.vel;
  $("gGiro").textContent = g.giro;
  $("gPR").textContent = `${g.p.toFixed(1)}° / ${g.r.toFixed(1)}°`;
  $("gPps").textContent = g.pps;
  $("gRssi").textContent = g.link ? `${g.rssi} dBm` : "--";
  $("gBar").style.left = `calc(${50 + g.giro / 2}% - 3px)`;

  const m = d.imu;
  $("imuOk").textContent = m.ok ? "ok" : "no responde";
  $("iPR").textContent = `${m.p.toFixed(1)}° / ${m.r.toFixed(1)}°`;
  $("iA").textContent = `${m.ax.toFixed(2)} ${m.ay.toFixed(2)} ${m.az.toFixed(2)}`;
  $("iG").textContent = `${m.gx.toFixed(0)} ${m.gy.toFixed(0)} ${m.gz.toFixed(0)}`;
  $("iM").textContent = `${m.g.toFixed(2)} g · ${m.t.toFixed(1)} °C`;
  $("iLev").textContent = `${d.lev ? "SÍ" : "no"} (${d.nlev} veces)`;
  horizonte(m.p, m.r);

  $("dfOk").textContent = d.df.ok ? "responde" : "sin respuesta";
  $("dfBusy").textContent = d.df.busy ? "sonando" : "libre";
  $("dfArch").textContent = d.df.arch < 0 ? "--" : d.df.arch;
  $("dfEv").textContent = d.df.ev;

  $("batV").textContent = `${d.bat.toFixed(2)} V`;
  $("batP").textContent = `${d.batp}%`;
  $("batBar").style.width = `${d.batp}%`;
  $("batBar").style.background = d.batp < 20 ? "var(--mal)" : d.batp < 50 ? "var(--aviso)" : "var(--ok)";
  $("sUp").textContent = `${d.up} s`;
  $("sHeap").textContent = `${(d.heap / 1024).toFixed(0)} KB`;
  $("sPsram").textContent = `${(d.psramLibre / 1048576).toFixed(2)} MB`;
  $("sCli").textContent = d.cli;
}

function barra(el, v) {
  const p = Math.abs(v) / 255 * 50;
  el.style.width = `${p}%`;
  el.style.left = v >= 0 ? "50%" : `${50 - p}%`;
  el.style.background = v >= 0 ? "var(--ok)" : "var(--mal)";
}

function horizonte(pitch, roll) {
  const c = $("horizonte"), x = c.getContext("2d");
  const w = c.width, h = c.height;
  x.save();
  x.fillStyle = "#3b2a1a";
  x.fillRect(0, 0, w, h);
  x.translate(w / 2, h / 2 + pitch * 1.5);
  x.rotate(-roll * Math.PI / 180);
  x.fillStyle = "#1f5f99";
  x.fillRect(-w * 2, -h * 4, w * 4, h * 4);
  x.strokeStyle = "#fff";
  x.lineWidth = 2;
  x.beginPath();
  x.moveTo(-w, 0);
  x.lineTo(w, 0);
  x.stroke();
  x.restore();
  x.strokeStyle = "#ffc531";
  x.lineWidth = 3;
  x.beginPath();
  x.moveTo(w / 2 - 40, h / 2);
  x.lineTo(w / 2 - 12, h / 2);
  x.moveTo(w / 2 + 12, h / 2);
  x.lineTo(w / 2 + 40, h / 2);
  x.stroke();
}

function marcarFuente(f) {
  fuente = f;
  document.querySelectorAll("[data-fuente]").forEach((b) => b.classList.toggle("activo", b.dataset.fuente === f));
}

function motores(a, b) {
  $("mA").value = a;
  $("mB").value = b;
  $("oA").textContent = a;
  $("oB").textContent = b;
}

setInterval(() => {
  if (fuente !== "web") return;
  enviar(`m ${$("mA").value} ${$("mB").value}`);
}, 200);

setInterval(() => {
  enviar(`t ${Math.round(performance.now())}`);
  if (Date.now() - ultimoTel > 2000) {
    ["nS3", "ePcS3", "eS3G", "nG"].forEach((id) => clase($(id), false));
  }
}, 2000);

document.querySelectorAll("[data-fuente]").forEach((b) =>
  b.addEventListener("click", () => {
    motores(0, 0);
    enviar(`fuente ${b.dataset.fuente}`);
    marcarFuente(b.dataset.fuente);
  })
);

["mA", "mB"].forEach((id) =>
  $(id).addEventListener("input", () => motores(+$("mA").value, +$("mB").value))
);

$("pot").addEventListener("input", () => ($("oP").textContent = $("pot").value));

document.querySelectorAll("[data-dir]").forEach((b) =>
  b.addEventListener("click", () => {
    const p = +$("pot").value;
    const t = { f: [p, p], b: [-p, -p], l: [-p, p], r: [p, -p], s: [0, 0] }[b.dataset.dir];
    if (fuente !== "web" && b.dataset.dir !== "s") return log("Cambia a control web para mover los motores");
    motores(t[0], t[1]);
    enviar(`m ${t[0]} ${t[1]}`);
  })
);

$("btnSeq").addEventListener("click", () => {
  motores(0, 0);
  enviar("seq");
});

document.addEventListener("keydown", (e) => {
  if (e.key === " ") {
    motores(0, 0);
    enviar("m 0 0");
    e.preventDefault();
  }
});

$("btnPing").addEventListener("click", () => {
  pingId = 1 + Math.floor(Math.random() * 60000);
  pingT0 = performance.now();
  $("pingRes").textContent = "PC → S3 → guante → S3 → PC: esperando...";
  enviar(`ping ${pingId}`);
  const id = pingId;
  setTimeout(() => {
    if (pingId === id) {
      $("pingRes").textContent = "PC → S3 → guante → S3 → PC: sin respuesta del guante";
      log("Ping de 3 nodos sin respuesta");
      pingId = 0;
    }
  }, 3000);
});

$("btnVideo").addEventListener("click", () => {
  videoOn = !videoOn;
  $("video").src = videoOn ? `http://${HOST}:81/stream?${Date.now()}` : "";
  $("sinVideo").style.display = videoOn ? "none" : "grid";
  $("btnVideo").textContent = videoOn ? "Detener video" : "Iniciar video";
});

$("btnFoto").addEventListener("click", () => window.open(`http://${HOST}:81/capture?${Date.now()}`, "_blank"));

$("camFs").addEventListener("change", (e) => enviar(`cam fs ${e.target.value}`));
$("camQ").addEventListener("change", (e) => enviar(`cam q ${e.target.value}`));
$("camV").addEventListener("change", (e) => enviar(`cam vflip ${e.target.checked ? 1 : 0}`));
$("camH").addEventListener("change", (e) => enviar(`cam hmirror ${e.target.checked ? 1 : 0}`));
$("camB").addEventListener("change", (e) => enviar(`cam brillo ${e.target.value}`));

document.querySelectorAll("[data-pista]").forEach((b) =>
  b.addEventListener("click", () => enviar(`pista ${b.dataset.pista}`))
);
$("btnPista").addEventListener("click", () => enviar(`pista ${$("pistaN").value}`));
$("btnDfStop").addEventListener("click", () => enviar("dfstop"));
$("btnDfInfo").addEventListener("click", () => enviar("dfinfo"));
$("vol").addEventListener("input", () => ($("oVol").textContent = $("vol").value));
$("vol").addEventListener("change", () => enviar(`vol ${$("vol").value}`));

document.querySelectorAll("[data-ojos]").forEach((b) =>
  b.addEventListener("click", () => enviar(`ojos ${b.dataset.ojos}`))
);

$("btnLimpiar").addEventListener("click", () => ($("log").textContent = ""));

horizonte(0, 0);
conectar();
