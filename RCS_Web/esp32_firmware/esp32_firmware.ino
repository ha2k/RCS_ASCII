/*
 * RCS_Web - Studer A820MCH Serial Remote Controller
 * ESP32 WiFi-to-Serial Bridge
 *
 * Replaces the Processing desktop app with a web interface.
 * ESP32 serves a web UI and bridges WebSocket commands to
 * UART serial (9600 baud) for the Studer A820MCH tape recorder.
 *
 * Based on RCS_ASCII v2.1 by David Smitmajer (2013)
 *
 * Wiring:
 *   ESP32 GPIO17 (TX2) -> Studer A820 Serial RX
 *   ESP32 GPIO16 (RX2) -> Studer A820 Serial TX
 *   ESP32 GND          -> Studer A820 GND
 *
 * Libraries required:
 *   - WebSockets by Markus Sattler (install via Arduino Library Manager)
 */

#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

// ===================== CONFIGURATION =====================

// WiFi mode: set USE_AP to true for Access Point mode,
// false to connect to an existing network.
#define USE_AP true

// Access Point settings (ESP32 creates its own network)
const char* ap_ssid     = "Studer_A820";
const char* ap_password = "studer820";

// Station mode settings (ESP32 joins existing network)
const char* sta_ssid     = "YourNetwork";
const char* sta_password = "YourPassword";

// Serial pins for Studer A820 (UART2)
#define STUDER_RX 16
#define STUDER_TX 17
#define STUDER_BAUD 9600

// Status LED (built-in on most ESP32 boards)
#define LED_PIN 2

// =========================================================

WebServer server(80);
WebSocketsServer webSocket(81);

// Serial receive buffer
String serialBuffer = "";
unsigned long lastSerialTime = 0;
const unsigned long SERIAL_TIMEOUT = 50; // ms

// Connected clients count
uint8_t connectedClients = 0;

// Forward declarations
void handleRoot();
void webSocketEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t length);
void sendToStuder(const char* cmd);
void broadcastToClients(String msg);

// ======================== HTML ============================
// The web UI is embedded directly in flash memory.
// See RCS_Web/web/index.html for the standalone version.

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, user-scalable=no">
<title>Studer A820MCH Remote</title>
<style>
*{margin:0;padding:0;box-sizing:border-box}
:root{
  --bg:#1a1a1a;--panel:#252525;--border:#3a3a3a;
  --text:#e0e0e0;--dim:#888;--accent:#ff9f1c;
  --green:#2ec46a;--red:#e74c3c;--blue:#3498db;
  --purple:#9b59b6;--yellow:#f1c40f;
}
body{font-family:'Courier New',monospace;background:var(--bg);color:var(--text);
  max-width:720px;margin:0 auto;padding:8px;user-select:none;-webkit-user-select:none}
h1{font-size:15px;text-align:center;color:var(--accent);padding:8px 0 2px;letter-spacing:1px}
.subtitle{text-align:center;font-size:10px;color:var(--dim);margin-bottom:10px}
.status{text-align:center;font-size:11px;margin-bottom:8px}
.dot{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:4px;vertical-align:middle}
.dot.on{background:var(--green)}.dot.off{background:var(--red)}

.section{background:var(--panel);border:1px solid var(--border);border-radius:6px;
  padding:8px;margin-bottom:8px}
.section-title{font-size:10px;color:var(--dim);text-transform:uppercase;
  letter-spacing:1px;margin-bottom:6px;border-bottom:1px solid var(--border);padding-bottom:4px}

/* Transport buttons */
.transport{display:grid;grid-template-columns:repeat(6,1fr);gap:4px}
.btn{background:#333;color:var(--text);border:1px solid #555;border-radius:4px;
  padding:12px 4px;font-family:inherit;font-size:13px;font-weight:bold;cursor:pointer;
  text-align:center;transition:background 0.1s,border-color 0.1s;-webkit-tap-highlight-color:transparent}
.btn:active{transform:scale(0.96)}
.btn.active{border-color:var(--accent);background:#3a3020}
.btn-rwd{border-color:#666}.btn-rwd.active{background:#2a2a40;border-color:var(--blue)}
.btn-fwd{border-color:#666}.btn-fwd.active{background:#2a2a40;border-color:var(--blue)}
.btn-stop{border-color:#888}.btn-stop.active{background:#333;border-color:#ccc}
.btn-play{border-color:#4a4}.btn-play.active{background:#1a3a1a;border-color:var(--green)}
.btn-rec{border-color:#a33}.btn-rec.active{background:#3a1a1a;border-color:var(--red)}
.btn-edit{border-color:#649}.btn-edit.active{background:#2a1a3a;border-color:var(--purple)}

/* Speed / EQ row */
.row{display:flex;gap:4px;flex-wrap:wrap;align-items:flex-start}
.col{flex:1;min-width:0}

.speed-grid{display:grid;grid-template-columns:repeat(4,1fr);gap:4px}
.btn-speed{padding:8px 2px;font-size:11px}
.btn-speed.active{background:#1a2a3a;border-color:var(--blue);color:var(--blue)}

.eq-grid{display:grid;grid-template-columns:repeat(2,1fr);gap:4px}
.btn-eq{padding:8px 4px;font-size:11px}
.btn-eq.active{background:#3a3010;border-color:var(--yellow);color:var(--yellow)}

/* Utility buttons */
.util-grid{display:grid;grid-template-columns:repeat(3,1fr);gap:4px}
.btn-util{padding:8px 2px;font-size:10px;color:var(--dim)}
.btn-util:active{background:#444}

/* Sliders */
.slider-group{margin:4px 0}
.slider-label{display:flex;justify-content:space-between;font-size:10px;color:var(--dim);margin-bottom:2px}
.slider-val{color:var(--purple)}
input[type=range]{width:100%;height:20px;-webkit-appearance:none;background:#111;
  border-radius:3px;outline:none;border:1px solid #444}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:16px;height:20px;
  background:var(--purple);border-radius:3px;cursor:pointer}
input[type=range]::-moz-range-thumb{width:16px;height:20px;background:var(--purple);
  border-radius:3px;cursor:pointer;border:none}

/* Channel grid */
.ch-grid{display:grid;grid-template-columns:repeat(8,1fr);gap:3px;text-align:center}
.ch-header{font-size:9px;color:var(--dim);padding:2px 0}
.btn-ch{padding:4px 0;font-size:9px;border-color:#3a5a3a}
.btn-ch.active{background:#1a3a1a;border-color:var(--green);color:var(--green)}

/* ISR (Input/Sync/Repro) grid */
.isr-grid{display:grid;grid-template-columns:repeat(8,1fr);gap:3px;text-align:center}
.btn-isr{padding:4px 0;font-size:8px;border-color:#5a3a3a}
.btn-isr.active{background:#3a1a1a;border-color:var(--red);color:var(--red)}

/* Query buttons */
.query-grid{display:grid;grid-template-columns:repeat(4,1fr);gap:4px}
.btn-query{padding:6px 2px;font-size:10px;background:#1a1a2a;border-color:#336}
.btn-query:active{background:#2a2a4a}

/* Console */
#console{background:#0a0a0a;color:#0f0;font-family:'Courier New',monospace;font-size:10px;
  width:100%;height:100px;border:1px solid #333;border-radius:4px;padding:4px;
  overflow-y:auto;white-space:pre-wrap;word-break:break-all;line-height:1.4}

/* Keyboard hint */
.keys{text-align:center;font-size:9px;color:#555;margin-top:6px}
.keys kbd{background:#333;padding:1px 4px;border-radius:2px;border:1px solid #555;margin:0 1px}
</style>
</head>
<body>

<h1>STUDER A820MCH</h1>
<p class="subtitle">Serial Remote Controller &mdash; ESP32 WiFi Bridge</p>
<div class="status" id="status"><span class="dot off" id="dot"></span><span id="statusText">Connecting...</span></div>

<!-- TRANSPORT -->
<div class="section">
  <div class="section-title">Transport</div>
  <div class="transport">
    <button class="btn btn-rwd" data-cmd="RWD" data-group="transport" onclick="sendTransport(this)">&#9664;&#9664;<br><small>RWD</small></button>
    <button class="btn btn-fwd" data-cmd="FWD" data-group="transport" onclick="sendTransport(this)">&#9654;&#9654;<br><small>FWD</small></button>
    <button class="btn btn-stop active" data-cmd="STP" data-group="transport" onclick="sendTransport(this)">&#9632;<br><small>STOP</small></button>
    <button class="btn btn-play" data-cmd="PLY" data-group="transport" onclick="sendTransport(this)">&#9654;<br><small>PLAY</small></button>
    <button class="btn btn-rec" data-cmd="REC" data-group="transport" onclick="sendTransport(this)">&#9679;<br><small>REC</small></button>
    <button class="btn btn-edit" data-cmd="EDI" data-group="transport" onclick="sendTransport(this)">&#9998;<br><small>EDIT</small></button>
  </div>
</div>

<div class="row">
  <!-- SPEED -->
  <div class="col section">
    <div class="section-title">Speed (IPS)</div>
    <div class="speed-grid">
      <button class="btn btn-speed" data-cmd="SSA" data-group="speed" onclick="sendRadio(this)">3.75</button>
      <button class="btn btn-speed" data-cmd="SSB" data-group="speed" onclick="sendRadio(this)">7.5</button>
      <button class="btn btn-speed" data-cmd="SSC" data-group="speed" onclick="sendRadio(this)">15</button>
      <button class="btn btn-speed" data-cmd="SSD" data-group="speed" onclick="sendRadio(this)">30</button>
    </div>
  </div>
  <!-- EQ -->
  <div class="col section" style="max-width:130px">
    <div class="section-title">EQ Norm</div>
    <div class="eq-grid">
      <button class="btn btn-eq" data-cmd="SCR" data-group="eq" onclick="sendRadio(this)">CCIR</button>
      <button class="btn btn-eq" data-cmd="SNB" data-group="eq" onclick="sendRadio(this)">NAB</button>
    </div>
  </div>
</div>

<!-- UTILITY -->
<div class="section">
  <div class="section-title">Utility</div>
  <div class="util-grid">
    <button class="btn btn-util" data-cmd="ZLO" onclick="sendCmd(this.dataset.cmd)">Zero Loc</button>
    <button class="btn btn-util" data-cmd="RTI" onclick="sendCmd(this.dataset.cmd)">Reset Timer</button>
    <button class="btn btn-util" data-cmd="RPL" onclick="sendCmd(this.dataset.cmd)">Rvrs Play</button>
  </div>
</div>

<!-- SLIDERS -->
<div class="section">
  <div class="section-title">Speed Control</div>
  <div class="slider-group">
    <div class="slider-label"><span>Wind Speed</span><span class="slider-val" id="spdVal">1024</span></div>
    <input type="range" id="spdSlider" min="0" max="24575" value="1024" oninput="updateSlider('spd',this.value)">
  </div>
  <div class="slider-group">
    <div class="slider-label"><span>Vari Speed</span><span class="slider-val" id="vspVal">1024</span></div>
    <input type="range" id="vspSlider" min="0" max="24575" value="1024" oninput="updateSlider('vsp',this.value)">
  </div>
</div>

<!-- CHANNELS RD/SF -->
<div class="section">
  <div class="section-title">Channels &mdash; RD / SF</div>
  <div class="ch-grid" id="chGrid"></div>
</div>

<!-- INPUT / SYNC / REPRO -->
<div class="section">
  <div class="section-title">Input / Sync / Repro</div>
  <div class="isr-grid" id="isrGrid"></div>
</div>

<!-- QUERIES -->
<div class="section">
  <div class="section-title">Status Queries</div>
  <div class="query-grid">
    <button class="btn btn-query" data-cmd="TM?" onclick="sendCmd(this.dataset.cmd)">Timecode?</button>
    <button class="btn btn-query" data-cmd="EQ?" onclick="sendCmd(this.dataset.cmd)">EQ Norm?</button>
    <button class="btn btn-query" data-cmd="NS?" onclick="sendCmd(this.dataset.cmd)">N.Speed?</button>
    <button class="btn btn-query" data-cmd="VS?" onclick="sendCmd(this.dataset.cmd)">V.Speed?</button>
  </div>
</div>

<!-- CONSOLE -->
<div class="section">
  <div class="section-title">Console</div>
  <div id="console"></div>
</div>

<div class="keys">
  Keyboard: <kbd>j</kbd> RWD <kbd>l</kbd> FWD <kbd>k</kbd> STOP <kbd>p</kbd> PLAY <kbd>r</kbd> REC <kbd>e</kbd> EDIT <kbd>q</kbd> Deselect
</div>

<script>
// WebSocket connection
let ws = null;
let reconnectTimer = null;
const WS_URL = 'ws://' + window.location.hostname + ':81';

function connect() {
  ws = new WebSocket(WS_URL);
  ws.onopen = function() {
    setStatus(true);
    log('Connected to ESP32');
  };
  ws.onclose = function() {
    setStatus(false);
    log('Disconnected');
    clearTimeout(reconnectTimer);
    reconnectTimer = setTimeout(connect, 2000);
  };
  ws.onerror = function() {
    ws.close();
  };
  ws.onmessage = function(e) {
    const msg = e.data;
    if (msg.startsWith('RX:')) {
      log('RX: ' + msg.substring(3));
    } else if (msg.startsWith('LOG:')) {
      log(msg.substring(4));
    } else {
      log(msg);
    }
  };
}

function setStatus(on) {
  document.getElementById('dot').className = 'dot ' + (on ? 'on' : 'off');
  document.getElementById('statusText').textContent = on ? 'Connected' : 'Disconnected';
}

function log(msg) {
  const c = document.getElementById('console');
  const ts = new Date().toLocaleTimeString('en-GB', {hour12:false});
  c.textContent += '[' + ts + '] ' + msg + '\n';
  c.scrollTop = c.scrollHeight;
  // Keep console bounded
  const lines = c.textContent.split('\n');
  if (lines.length > 200) {
    c.textContent = lines.slice(-100).join('\n');
  }
}

function sendCmd(cmd) {
  if (ws && ws.readyState === WebSocket.OPEN) {
    ws.send('CMD:' + cmd);
    log('TX: ' + cmd);
  } else {
    log('ERROR: Not connected');
  }
}

// Transport buttons: radio behavior (one active at a time, deselect sends STOP)
function sendTransport(el) {
  const btns = document.querySelectorAll('[data-group="transport"]');
  btns.forEach(b => b.classList.remove('active'));
  el.classList.add('active');
  sendCmd(el.dataset.cmd);
}

// Radio group buttons (speed, eq)
function sendRadio(el) {
  const group = el.dataset.group;
  document.querySelectorAll('[data-group="' + group + '"]').forEach(b => b.classList.remove('active'));
  el.classList.add('active');
  sendCmd(el.dataset.cmd);
}

// Sliders
function updateSlider(type, val) {
  document.getElementById(type + 'Val').textContent = val;
  const hexVal = parseInt(val).toString(16).toUpperCase().padStart(4, '0');
  if (ws && ws.readyState === WebSocket.OPEN) {
    ws.send((type === 'spd' ? 'SPD:' : 'VSP:') + val);
  }
  log((type === 'spd' ? 'Wind' : 'Vari') + ' Speed: ' + val + ' (0x' + hexVal + ')');
}

// Build channel grid (RD/SF for 8 channels)
function buildChannels() {
  const grid = document.getElementById('chGrid');
  let html = '';
  for (let i = 1; i <= 8; i++) html += '<div class="ch-header">CH' + i + '</div>';
  for (let i = 1; i <= 8; i++) {
    html += '<button class="btn btn-ch" data-ch="' + i + '" data-mode="RD" data-group="ch' + i + '" onclick="toggleCh(this)">RD</button>';
  }
  for (let i = 1; i <= 8; i++) {
    html += '<button class="btn btn-ch" data-ch="' + i + '" data-mode="SF" data-group="ch' + i + '" onclick="toggleCh(this)">SF</button>';
  }
  grid.innerHTML = html;
}

function toggleCh(el) {
  const group = el.dataset.group;
  document.querySelectorAll('[data-group="' + group + '"]').forEach(b => b.classList.remove('active'));
  el.classList.add('active');
  log('CH' + el.dataset.ch + ': ' + el.dataset.mode);
}

// Build ISR grid (Input/Sync/Repro for 8 channels)
function buildISR() {
  const grid = document.getElementById('isrGrid');
  let html = '';
  for (let i = 1; i <= 8; i++) html += '<div class="ch-header">CH' + i + '</div>';
  const modes = ['INPT', 'SYNC', 'REPR'];
  modes.forEach(function(mode) {
    for (let i = 1; i <= 8; i++) {
      html += '<button class="btn btn-isr" data-ch="' + i + '" data-mode="' + mode + '" data-group="isr' + i + '" onclick="toggleISR(this)">' + mode + '</button>';
    }
  });
  grid.innerHTML = html;
}

function toggleISR(el) {
  const group = el.dataset.group;
  document.querySelectorAll('[data-group="' + group + '"]').forEach(b => b.classList.remove('active'));
  el.classList.add('active');
  log('CH' + el.dataset.ch + ': ' + el.dataset.mode);
}

// Keyboard shortcuts
document.addEventListener('keydown', function(e) {
  // Don't trigger if typing in an input
  if (e.target.tagName === 'INPUT' || e.target.tagName === 'TEXTAREA') return;
  const map = {j:'RWD',l:'FWD',k:'STP',p:'PLY',r:'REC',e:'EDI'};
  if (e.key === 'q') {
    document.querySelectorAll('[data-group="transport"]').forEach(b => b.classList.remove('active'));
    sendCmd('STP');
    return;
  }
  if (map[e.key]) {
    const cmd = map[e.key];
    const btn = document.querySelector('[data-group="transport"][data-cmd="' + cmd + '"]');
    if (btn) sendTransport(btn);
  }
});

// Init
buildChannels();
buildISR();
connect();
</script>
</body>
</html>
)rawliteral";

// ===================== SETUP =============================

void setup() {
  // Debug serial
  Serial.begin(115200);
  Serial.println("\n=== Studer A820MCH Remote Controller ===");
  Serial.println("Starting...");

  // Status LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  // Studer serial (UART2)
  Serial2.begin(STUDER_BAUD, SERIAL_8N1, STUDER_RX, STUDER_TX);
  Serial.printf("Serial2 initialized: %d baud (RX=%d, TX=%d)\n",
                STUDER_BAUD, STUDER_RX, STUDER_TX);

  // WiFi
  if (USE_AP) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ap_ssid, ap_password);
    Serial.printf("AP Mode: SSID='%s'\n", ap_ssid);
    Serial.printf("IP: %s\n", WiFi.softAPIP().toString().c_str());
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.begin(sta_ssid, sta_password);
    Serial.printf("Connecting to '%s'", sta_ssid);
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 40) {
      delay(500);
      Serial.print(".");
      attempts++;
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("\nConnected! IP: %s\n", WiFi.localIP().toString().c_str());
    } else {
      Serial.println("\nWiFi connection failed! Starting AP as fallback...");
      WiFi.mode(WIFI_AP);
      WiFi.softAP(ap_ssid, ap_password);
      Serial.printf("Fallback AP: SSID='%s', IP: %s\n",
                    ap_ssid, WiFi.softAPIP().toString().c_str());
    }
  }

  // Web server
  server.on("/", handleRoot);
  server.onNotFound([]() {
    server.send(302, "text/plain", "");
    server.sendHeader("Location", "/");
  });
  server.begin();
  Serial.println("HTTP server started on port 80");

  // WebSocket
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);
  Serial.println("WebSocket server started on port 81");

  digitalWrite(LED_PIN, HIGH);
  Serial.println("Ready!");
}

// ===================== LOOP ==============================

void loop() {
  webSocket.loop();
  server.handleClient();

  // Read serial data from Studer and forward to WebSocket clients
  while (Serial2.available()) {
    char c = Serial2.read();
    serialBuffer += c;
    lastSerialTime = millis();
  }

  // Send buffered serial data after timeout (batch small reads)
  if (serialBuffer.length() > 0 && (millis() - lastSerialTime > SERIAL_TIMEOUT)) {
    Serial.printf("Studer RX: %s\n", serialBuffer.c_str());
    broadcastToClients("RX:" + serialBuffer);
    serialBuffer = "";
  }
}

// ===================== HANDLERS ==========================

void handleRoot() {
  server.send(200, "text/html", index_html);
}

void webSocketEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t length) {
  switch (type) {
    case WStype_DISCONNECTED:
      connectedClients--;
      Serial.printf("[WS] Client #%u disconnected (total: %u)\n", num, connectedClients);
      break;

    case WStype_CONNECTED:
      connectedClients++;
      {
        IPAddress ip = webSocket.remoteIP(num);
        Serial.printf("[WS] Client #%u connected from %s (total: %u)\n",
                      num, ip.toString().c_str(), connectedClients);
        webSocket.sendTXT(num, "LOG:Connected to Studer A820MCH controller");
      }
      break;

    case WStype_TEXT:
      {
        String msg = String((char*)payload);
        Serial.printf("[WS] Client #%u: %s\n", num, msg.c_str());

        if (msg.startsWith("CMD:")) {
          // 3-character command + CR
          String cmd = msg.substring(4);
          sendToStuder(cmd.c_str());
          broadcastToClients("LOG:" + cmd + " sent");
        }
        else if (msg.startsWith("SPD:")) {
          // Wind speed value
          int val = msg.substring(4).toInt();
          String hexStr = String(val, HEX);
          hexStr.toUpperCase();
          while (hexStr.length() < 4) hexStr = "0" + hexStr;
          Serial.printf("Wind speed: %d (0x%s)\n", val, hexStr.c_str());
          broadcastToClients("LOG:Wind spd=" + String(val) + " (0x" + hexStr + ")");
        }
        else if (msg.startsWith("VSP:")) {
          // Vari speed value
          int val = msg.substring(4).toInt();
          String hexStr = String(val, HEX);
          hexStr.toUpperCase();
          while (hexStr.length() < 4) hexStr = "0" + hexStr;
          Serial.printf("Vari speed: %d (0x%s)\n", val, hexStr.c_str());
          broadcastToClients("LOG:Vari spd=" + String(val) + " (0x" + hexStr + ")");
        }
      }
      break;

    default:
      break;
  }
}

void sendToStuder(const char* cmd) {
  // Send each character individually (matches original Processing behavior)
  for (int i = 0; cmd[i] != '\0'; i++) {
    Serial2.write(cmd[i]);
  }
  Serial2.write(13); // Carriage return terminator
  Serial.printf("Studer TX: %s\\r\n", cmd);

  // Blink LED briefly
  digitalWrite(LED_PIN, LOW);
  delay(30);
  digitalWrite(LED_PIN, HIGH);
}

void broadcastToClients(String msg) {
  webSocket.broadcastTXT(msg);
}
