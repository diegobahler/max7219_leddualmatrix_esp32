// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 10A · INTERFAZ WEB (HTML/CSS/JS)
// No copiar este contenido dentro del .ino: vive en su propia pestaña.
// IMPORTANTE: no borrar ni la primera linea (R"WEBPAGE() ni la ultima
// ()WEBPAGE";) — son los delimitadores del texto.
// ═══════════════════════════════════════════════════════════════════
static const char INDEX_HTML[] PROGMEM = R"WEBPAGE(
<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>WLEDMATRIX // CONTROL ROOM</title>
<link href="https://fonts.googleapis.com/css2?family=Orbitron:wght@500;700;900&family=Share+Tech+Mono&display=swap" rel="stylesheet">
<style>
:root{--bg:#070b12;--panel:#0c1420;--linea:#16324a;--neon:#00f0ff;--neon2:#ff2a6d;--txt:#d2f6ff;--mut:#5f7a8a;}
*{box-sizing:border-box}
body{background:radial-gradient(circle at 20% -10%,#0e2033 0%,#070b12 55%);color:var(--txt);font-family:'Share Tech Mono',monospace;margin:0;padding:16px;-webkit-text-size-adjust:100%}
header{text-align:center;margin-bottom:6px}
h1{font-family:'Orbitron';font-size:1.25rem;letter-spacing:3px;margin:8px 0 2px;color:#fff;text-shadow:0 0 12px rgba(0,240,255,.6)}
h1 span{color:var(--neon)}
.sub{color:var(--mut);font-size:.72rem;letter-spacing:2px;margin:0}
.led{width:9px;height:9px;border-radius:50%;background:#22ff88;box-shadow:0 0 10px #22ff88;display:inline-block;margin-right:6px;animation:pulso 1.6s infinite}
@keyframes pulso{50%{opacity:.35}}
section{background:var(--panel);border:1px solid var(--linea);border-radius:12px;padding:14px;margin:14px 0;box-shadow:0 0 18px rgba(0,240,255,.06)}
h2{font-family:'Orbitron';color:var(--neon);font-size:.8rem;letter-spacing:2px;margin:0 0 12px;border-bottom:1px dashed var(--linea);padding-bottom:8px}
h2 small{color:var(--mut);letter-spacing:1px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px}
.kpi{background:#091220;border:1px solid #123049;border-radius:8px;padding:8px 10px}
.kpi .l{font-size:.62rem;color:var(--mut);letter-spacing:1px;margin-bottom:4px}
.kpi .v{font-family:'Orbitron';font-size:.9rem;color:var(--neon)}
.kpi .v.rosa{color:var(--neon2)}
.estado-on{color:#22ff88}.estado-off{color:var(--neon2)}
.fila{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin:8px 0}
input[type=text],input[type=password],input[type=number],select{background:#091220;border:1px solid #1c3b57;color:var(--txt);border-radius:6px;padding:9px;font-family:inherit;font-size:.9rem;min-width:0}
input[type=text]{flex:1}
input[type=range]{flex:1;accent-color:var(--neon)}
.chk{display:flex;align-items:center;gap:8px;background:#091220;border:1px solid #123049;border-radius:8px;padding:9px 12px;font-size:.85rem;cursor:pointer}
.chk input{accent-color:var(--neon);width:16px;height:16px}
button{background:linear-gradient(90deg,#00f0ff,#0090ff);border:0;color:#02131a;font-family:'Orbitron';font-weight:700;font-size:.7rem;letter-spacing:1px;padding:10px 14px;border-radius:6px;cursor:pointer}
button:active{transform:scale(.97)}
.btn-del{background:var(--neon2);color:#fff;padding:8px 12px}
.filaLinea{display:flex;gap:8px;margin:7px 0;align-items:center}
.filaLinea .vel{width:76px}
.nota{font-size:.68rem;color:var(--mut);margin-top:6px}
#toast{position:fixed;bottom:16px;left:50%;transform:translateX(-50%);background:#0d2b3d;border:1px solid var(--neon);color:var(--txt);padding:9px 18px;border-radius:20px;font-size:.8rem;opacity:0;transition:opacity .3s;pointer-events:none;z-index:9}
</style>
</head>
<body>
<header>
  <h1><span class="led"></span>WLEDMATRIX <span>// CONTROL ROOM</span></h1>
  <p class="sub">webcontrol panel ----- accesible y online</p>
</header>

<section>
  <h2>01 &middot; DATOS GENERALES <small>/ conexion &middot; clima &middot; hora &middot; fecha &middot; dolar</small></h2>
  <div class="grid">
    <div class="kpi"><div class="l">WIFI SSID</div><div class="v" id="e-ssid">—</div></div>
    <div class="kpi"><div class="l">IP</div><div class="v" id="e-ip">—</div></div>
    <div class="kpi"><div class="l">MODO</div><div class="v" id="e-modo">—</div></div>
    <div class="kpi"><div class="l">SEÑAL</div><div class="v" id="e-rssi">—</div></div>
    <div class="kpi"><div class="l">INTERNET</div><div class="v" id="e-internet">—</div></div>
    <div class="kpi"><div class="l">HORA</div><div class="v" id="e-hora">—</div></div>
    <div class="kpi"><div class="l">FECHA</div><div class="v" id="e-fecha">—</div></div>
    <div class="kpi"><div class="l">CLIMA</div><div class="v" id="e-clima">—</div></div>
    <div class="kpi"><div class="l">DOLAR OFICIAL C/V</div><div class="v" id="e-dof">—</div></div>
    <div class="kpi"><div class="l">DOLAR BLUE C/V</div><div class="v rosa" id="e-dbl">—</div></div>
  </div>
</section>

<section>
  <h2>02 &middot; BRILLO <small>/ minimo por defecto &middot; artnet media potencia</small></h2>
  <div class="fila"><input type="range" id="brillo" min="1" max="15" value="1"><span id="brilloV" style="width:30px;text-align:right">1</span></div>
  <div class="nota">Este brillo se usa en funcionamiento normal. Cuando Art-Net toma control, los paneles pasan automaticamente a media potencia y al soltar vuelven a este valor.</div>
</section>

<section>
  <h2>03 &middot; DATOS EN MATRIZ <small>/ que mostrar en el ciclo</small></h2>
  <div class="fila">
    <label class="chk"><input type="checkbox" id="chk-hora">Hora</label>
    <label class="chk"><input type="checkbox" id="chk-fecha">Fecha</label>
    <label class="chk"><input type="checkbox" id="chk-clima">Clima</label>
    <label class="chk"><input type="checkbox" id="chk-dolar">Dolar</label>
    <label class="chk"><input type="checkbox" id="chk-btc">Bitcoin</label>
    <label class="chk"><input type="checkbox" id="chk-ip">IP</label>
    <label class="chk"><input type="checkbox" id="chk-cuenta">Conteo regresivo</label>
  </div>
  <div class="fila">
    <label>Segundos <input type="number" id="cuentaValor" min="5" max="36000" value="60" style="width:90px"></label>
    <label>Provincia <select id="provincia"></select></label>
    <button onclick="guardarDatos()">APLICAR</button>
  </div>
</section>

<section>
  <h2>04 &middot; MENSAJES <small>/ efecto aleatorio &middot; solo velocidad</small></h2>
  <div id="listaLineas"></div>
  <div class="fila">
    <button onclick="agregarLinea()">+ AGREGAR LINEA</button>
    <button onclick="guardarLineas()">GUARDAR MENSAJES</button>
  </div>
  <div class="nota">Cada mensaje recibe un efecto aleatorio por ciclo (scroll doble, parpadeo, strobo, ascii, scan, wipe, crecer arriba/abajo, disolver).</div>
</section>

<section>
  <h2>05 &middot; CONEXION WIFI <small>/ credenciales</small></h2>
  <div class="fila">
    <input type="text" id="wifi-ssid" placeholder="SSID de la red">
    <input type="password" id="wifi-pass" placeholder="clave">
    <button onclick="guardarWifi()">GUARDAR Y CONECTAR</button>
  </div>
  <div class="nota">Luego de guardar, el dispositivo se reinicia para aplicar la nueva red.</div>
</section>

<section>
  <h2>06 &middot; ART-NET <small>/ udp 6454</small></h2>
  <div class="fila">
    <label class="chk"><input type="checkbox" id="chk-artnet" onchange="toggleArtNet()">Escucha activada</label>
  </div>
  <div class="grid">
    <div class="kpi"><div class="l">MATRIZ 1 &middot; UNIVERSO 0</div><div class="v" id="e-a0">—</div></div>
    <div class="kpi"><div class="l">MATRIZ 2 &middot; UNIVERSO 1</div><div class="v" id="e-a1">—</div></div>
  </div>
  <div class="nota">Matriz 1 = universo 0 &middot; canales 1-256. Matriz 2 = universo 1 &middot; canales 1-256 (control independiente). Sin paquetes durante 2 segundos vuelve al ciclo normal.</div>
</section>

<div id="toast"></div>

<script>
const provincias=["Buenos Aires (CABA)","Buenos Aires (La Plata)","Catamarca","Chaco","Chubut","Cordoba","Corrientes","Entre Rios","Formosa","Jujuy","La Pampa","La Rioja","Mendoza","Misiones","Neuquen","Rio Negro","Salta","San Juan","San Luis","Santa Cruz","Santa Fe","Santiago del Estero","Tierra del Fuego","Tucuman"];
let estadoCargado=false;let cuentaServidor=null;
const $=id=>document.getElementById(id);
function avisar(m){const t=$('toast');t.textContent=m;t.style.opacity=1;setTimeout(()=>t.style.opacity=0,2200);}
function cargarProvincias(){const s=$('provincia');provincias.forEach((p,i)=>{const o=document.createElement('option');o.value=i;o.textContent=p;s.appendChild(o);});}
async function cargarEstado(){try{
const r=await fetch('/estado');const d=await r.json();
$('e-ssid').textContent=d.ssid||'(sin red)';
$('e-ip').textContent=d.ip;$('e-modo').textContent=d.modo;
$('e-rssi').textContent=d.rssi+' dBm';
$('e-internet').textContent=d.internet?'online':'sin internet';
$('e-internet').className='v '+(d.internet?'estado-on':'estado-off');
$('e-hora').textContent=d.hora;$('e-fecha').textContent=d.fecha;
$('e-clima').textContent=(d.temp!==null?d.temp+' °C':'--')+' · '+d.ciudad;
$('e-dof').textContent=d.dofC>0?d.dofC+' / '+d.dofV:'--';
$('e-dbl').textContent=d.dblC>0?d.dblC+' / '+d.dblV:'--';
$('e-a0').textContent=d.a0?'EN CONTROL':'libre';
$('e-a0').className='v '+(d.a0?'estado-off':'estado-on');
$('e-a1').textContent=d.a1?'EN CONTROL':'libre';
$('e-a1').className='v '+(d.a1?'estado-off':'estado-on');
$('chk-artnet').checked=d.artnet;
if(d.mCuenta!==cuentaServidor){$('chk-cuenta').checked=d.mCuenta;cuentaServidor=d.mCuenta;}
if(!estadoCargado){
 $('brillo').value=d.brillo;$('brilloV').textContent=d.brillo;
 $('chk-hora').checked=d.mHora;$('chk-fecha').checked=d.mFecha;
 $('chk-clima').checked=d.mClima;$('chk-dolar').checked=d.mDolar;
 $('chk-btc').checked=d.mBtc;$('chk-ip').checked=d.mIP;
 $('cuentaValor').value=d.cuentaValor;$('provincia').value=d.provincia;
 estadoCargado=true;
}
}catch(e){}}
function agregarLinea(t,v){t=t||'';v=v||60;
const div=document.createElement('div');div.className='filaLinea';
div.innerHTML='<input type="text" class="txt" maxlength="120" placeholder="texto del mensaje"><label style="font-size:.65rem;color:#5f7a8a">VEL<input type="number" class="vel" min="1" max="100" value="60"></label><button class="btn-del" onclick="this.parentNode.remove()">X</button>';
div.querySelector('.txt').value=t;div.querySelector('.vel').value=v;
$('listaLineas').appendChild(div);}
async function cargarLineas(){try{
const r=await fetch('/lineas');const d=await r.json();
$('listaLineas').innerHTML='';
if(d.lineas&&d.lineas.length){d.lineas.forEach(l=>agregarLinea(l.t,l.v));}else{agregarLinea();}
}catch(e){}}
function leerLineas(){return[...document.querySelectorAll('#listaLineas .filaLinea')]
 .map(f=>({t:f.querySelector('.txt').value,v:parseInt(f.querySelector('.vel').value)||60}))
 .filter(l=>l.t.length);}
async function guardarLineas(){await fetch('/lineas',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({lineas:leerLineas()})});avisar('Mensajes guardados');cargarLineas();}
async function guardarDatos(){const b={hora:$('chk-hora').checked,fecha:$('chk-fecha').checked,clima:$('chk-clima').checked,dolar:$('chk-dolar').checked,btc:$('chk-btc').checked,ip:$('chk-ip').checked,cuenta:$('chk-cuenta').checked,cuentaValor:parseInt($('cuentaValor').value)||60,provincia:parseInt($('provincia').value)||0,brillo:parseInt($('brillo').value)};
await fetch('/datos',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});avisar('Datos aplicados');}
async function guardarWifi(){if(!$('wifi-ssid').value){avisar('Ingrese el SSID');return;}
const b={ssid:$('wifi-ssid').value,pass:$('wifi-pass').value};
await fetch('/wifi',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});
avisar('Guardado. Reiniciando...');}
async function toggleArtNet(){await fetch('/artnet',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({habilitado:$('chk-artnet').checked})});avisar('Art-Net actualizado');}
$('brillo').addEventListener('input',()=>$('brilloV').textContent=$('brillo').value);
$('brillo').addEventListener('change',guardarDatos);
cargarProvincias();cargarLineas();cargarEstado();setInterval(cargarEstado,1000);
</script>
</body>
</html>
)WEBPAGE";