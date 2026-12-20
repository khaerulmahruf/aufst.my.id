/*
  ESP32 Arcade: Snake & Space Shooter di OLED SSD1306 128x64,
  dikendalikan smartphone lewat WiFi (HTTP port 80 + WebSocket port 81).

  Khaerul Mahruf · UAS Internet of Things · Politeknik Prestasi Prima
  Board  : ESP32 Dev Module (ESP32 DevKit 30 pin, CP2102), esp32 core 3.x
  Library: Adafruit SSD1306, Adafruit GFX, WebSockets (Markus Sattler)

  Wiring (lihat laporan subbab 3.2):
    OLED SDA -> GPIO21, SCL -> GPIO22, VCC -> 3V3, GND -> GND
    Buzzer + -> GPIO25
    LED hijau (terhubung) -> 220 ohm -> GPIO18
    LED merah (hit / game over) -> 220 ohm -> GPIO19

  Protokol:
    HP  -> ESP32 : "m:<0..127>"  bit0 UP, bit1 DOWN, bit2 LEFT, bit3 RIGHT, bit4 A, bit5 B, bit6 START
    ESP32 -> HP  : {"g":"SNAKE","st":"play","s":12,"h":40,"l":1,"snd":1}  dan  {"ev":"hit|eat|over"}
*/
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- Pengaturan ----------
const char* WIFI_SSID = "ISI_NAMA_WIFI";      // Wokwi: "Wokwi-GUEST"
const char* WIFI_PASS = "ISI_PASSWORD_WIFI";  // Wokwi: ""
const char* AP_SSID   = "ESP32-ARCADE";       // hotspot cadangan
const char* AP_PASS   = "arcade123";          // minimal 8 karakter

#define PIN_SDA    21
#define PIN_SCL    22
#define PIN_BUZZER 25
#define PIN_LED_G  18
#define PIN_LED_R  19

#define W 128
#define H 64
const uint32_t FRAME_MS = 33;   // ~30 fps
const uint32_t PUSH_MS  = 150;  // kirim status ke HP

Adafruit_SSD1306 oled(W, H, &Wire, -1);
WebServer server(80);
WebSocketsServer ws(81);
Preferences prefs;

// ---------- Input ----------
enum { B_UP = 1, B_DOWN = 2, B_LEFT = 4, B_RIGHT = 8, B_A = 16, B_B = 32, B_START = 64 };
uint8_t clientMask[8] = {0};   // keadaan tombol per HP, digabung jadi satu controller
uint8_t held = 0;              // tombol yang sedang ditekan
uint8_t latch = 0;             // tombol yang baru ditekan sejak frame terakhir
uint8_t clients = 0;

void recomputeHeld() {
  uint8_t m = 0;
  for (uint8_t i = 0; i < 8; i++) m |= clientMask[i];
  latch |= m & ~held;          // penekanan singkat di antara dua frame tetap terbaca
  held = m;
}
uint8_t takePressed() { uint8_t p = latch; latch = 0; return p; }

// ---------- State ----------
enum State { MENU, PLAY, PAUSE, OVER };
State state = MENU;
uint8_t game = 0, menuSel = 0;      // 0 = Snake, 1 = Space Shooter
bool sound = true;
uint16_t hiSnake = 0, hiShoot = 0;
uint32_t score = 0;
uint8_t lives = 0;
uint32_t overAt = 0, redUntil = 0, lastFrame = 0, lastPush = 0;
String ipStr = "-", lastJson = "";

void beep(int freq, int ms) { if (sound) tone(PIN_BUZZER, freq, ms); }
void sendEv(const char* e) { String j = String("{\"ev\":\"") + e + "\"}"; ws.broadcastTXT(j); }

void gameOver(uint32_t now) {
  state = OVER; overAt = now;
  if (game == 0 && score > hiSnake) { hiSnake = score; prefs.putUShort("hs", hiSnake); }
  if (game == 1 && score > hiShoot) { hiShoot = score; prefs.putUShort("hx", hiShoot); }
  beep(180, 400); sendEv("over");
}

// ---------- Snake ----------
#define SW 32        // 32 x 13 sel, 4x4 piksel, di bawah baris skor
#define SH 13
#define CELL 4
#define TOP 12
struct Cell { int8_t x, y; };
Cell snake[SW * SH];
int snakeLen;
int8_t dx, dy, ndx, ndy;
Cell food;
uint16_t stepMs;
uint32_t lastStep;

void placeFood() {
  while (true) {
    Cell f = { (int8_t)random(SW), (int8_t)random(SH) };
    bool free = true;
    for (int i = 0; i < snakeLen; i++) if (snake[i].x == f.x && snake[i].y == f.y) { free = false; break; }
    if (free) { food = f; return; }
  }
}
void snakeStart(uint32_t now) {
  snakeLen = 3;
  for (int i = 0; i < snakeLen; i++) snake[i] = { (int8_t)(10 - i), 6 };
  dx = ndx = 1; dy = ndy = 0;
  stepMs = 170; lastStep = now; score = 0; lives = 1;
  placeFood();
}
void snakeUpdate(uint32_t now, uint8_t p) {
  uint8_t in = held | p;                                   // tidak bisa berbalik 180 derajat
  if ((in & B_UP) && dy == 0)         { ndx = 0;  ndy = -1; }
  else if ((in & B_DOWN) && dy == 0)  { ndx = 0;  ndy = 1;  }
  else if ((in & B_LEFT) && dx == 0)  { ndx = -1; ndy = 0;  }
  else if ((in & B_RIGHT) && dx == 0) { ndx = 1;  ndy = 0;  }
  if (now - lastStep < stepMs) return;
  lastStep = now; dx = ndx; dy = ndy;
  Cell h = { (int8_t)(snake[0].x + dx), (int8_t)(snake[0].y + dy) };
  if (h.x < 0 || h.y < 0 || h.x >= SW || h.y >= SH) { gameOver(now); return; }
  bool eat = (h.x == food.x && h.y == food.y);
  int check = eat ? snakeLen : snakeLen - 1;               // ekor ikut bergerak bila tidak makan
  for (int i = 0; i < check; i++) if (snake[i].x == h.x && snake[i].y == h.y) { gameOver(now); return; }
  if (eat && snakeLen < SW * SH) snakeLen++;
  for (int i = snakeLen - 1; i > 0; i--) snake[i] = snake[i - 1];
  snake[0] = h;
  if (eat) {
    score++;
    stepMs = (stepMs > 75) ? stepMs - 5 : 70;              // 170 ms turun 5 ms per makan, minimal 70 ms
    beep(1800, 30); sendEv("eat"); placeFood();
  }
}

// ---------- Space Shooter ----------
#define MAXB 6
#define MAXE 8
struct Obj { float x, y; bool on; };
Obj bullets[MAXB], enemies[MAXE];
float shipX;
uint32_t lastShot, lastSpawn, spawnMs, invUntil;

void shootStart(uint32_t now) {
  shipX = 60;
  for (auto &b : bullets) b.on = false;
  for (auto &e : enemies) e.on = false;
  score = 0; lives = 3; spawnMs = 1100; lastSpawn = now; lastShot = 0; invUntil = 0;
}
void shootUpdate(uint32_t now, uint8_t p) {
  uint8_t in = held | p;
  if (in & B_LEFT)  shipX -= 2.5;
  if (in & B_RIGHT) shipX += 2.5;
  shipX = constrain(shipX, 0, W - 9);
  if ((in & B_A) && now - lastShot >= 170) {               // tahan A = tembak otomatis tiap 170 ms
    for (auto &b : bullets) if (!b.on) { b = { shipX + 4, 54, true }; lastShot = now; beep(2400, 8); break; }
  }
  for (auto &b : bullets) if (b.on) { b.y -= 4; if (b.y < 10) b.on = false; }
  float speed = 0.6 + score / 200.0; if (speed > 2.2) speed = 2.2;
  if (now - lastSpawn >= spawnMs) {                        // interval muncul 1100 ms -> 350 ms
    lastSpawn = now;
    for (auto &e : enemies) if (!e.on) { e = { (float)random(0, W - 7), 10, true }; break; }
    spawnMs = (spawnMs > 375) ? spawnMs - 25 : 350;
  }
  for (auto &e : enemies) {
    if (!e.on) continue;
    e.y += speed;
    if (e.y > H) { e.on = false; continue; }
    for (auto &b : bullets) {
      if (b.on && b.x >= e.x - 1 && b.x <= e.x + 7 && b.y >= e.y && b.y <= e.y + 5) {
        b.on = false; e.on = false; score += 10; beep(900, 25); break;
      }
    }
    if (e.on && now >= invUntil && e.x + 7 >= shipX && e.x <= shipX + 8 && e.y + 5 >= 56) {
      e.on = false; lives--; invUntil = now + 1500; redUntil = now + 300;   // kebal 1,5 detik
      beep(200, 120); sendEv("hit");
      if (lives == 0) { gameOver(now); return; }
    }
  }
}

void startGame(uint32_t now) {
  state = PLAY;
  if (game == 0) snakeStart(now); else shootStart(now);
  beep(1400, 60);
}

// ---------- Logika frame ----------
void updateFrame(uint32_t now) {
  uint8_t p = takePressed();
  switch (state) {
    case MENU:
      if (p & (B_UP | B_DOWN)) { menuSel ^= 1; beep(1200, 15); }
      if (p & B_B) { sound = !sound; prefs.putBool("snd", sound); beep(1500, 40); }
      if (p & (B_A | B_START)) { game = menuSel; startGame(now); }
      break;
    case PLAY:
      if (p & B_START) { state = PAUSE; beep(1000, 40); break; }
      if (game == 0) snakeUpdate(now, p); else shootUpdate(now, p);
      break;
    case PAUSE:
      if (p & B_START) { state = PLAY; lastStep = now; lastSpawn = now; }
      else if (p & B_B) state = MENU;
      break;
    case OVER:
      if (now - overAt < 700) break;                       // jeda agar tidak langsung mulai ulang
      if (p & (B_A | B_START)) startGame(now);
      else if (p & B_B) state = MENU;
      break;
  }
  digitalWrite(PIN_LED_R, (state == OVER || now < redUntil) ? HIGH : LOW);
}

// ---------- Tampilan OLED ----------
void textAt(int x, int y, const String &s, uint16_t c = SSD1306_WHITE) { oled.setTextColor(c); oled.setCursor(x, y); oled.print(s); }

void render(uint32_t now) {
  oled.clearDisplay();
  oled.setTextSize(1);
  if (state == MENU) {
    textAt(28, 0, "ESP32 ARCADE");
    oled.drawFastHLine(0, 10, W, SSD1306_WHITE);
    const char* names[2] = { "SNAKE", "SPACE SHOOTER" };
    for (int i = 0; i < 2; i++) {
      int y = 15 + i * 12;
      uint16_t c = SSD1306_WHITE;
      if (menuSel == i) { oled.fillRect(0, y - 2, W, 11, SSD1306_WHITE); c = SSD1306_BLACK; }
      textAt(4, y, (menuSel == i ? "> " : "  ") + String(names[i]), c);
      textAt(104, y, String(i == 0 ? hiSnake : hiShoot), c);
    }
    textAt(0, 44, ipStr);
    textAt(0, 55, clients ? "HP TERHUBUNG" : "BUKA IP DI HP");
    textAt(110, 55, sound ? "S+" : "S-");
  } else {
    textAt(0, 0, game == 0 ? "SNAKE" : "SHOOT");
    textAt(40, 0, "S:" + String(score));
    if (game == 0) textAt(86, 0, "H:" + String(hiSnake));
    else for (int i = 0; i < lives; i++) oled.fillTriangle(104 + i * 8, 7, 107 + i * 8, 1, 110 + i * 8, 7, SSD1306_WHITE);
    oled.drawFastHLine(0, 10, W, SSD1306_WHITE);
    if (game == 0) {
      for (int i = 0; i < snakeLen; i++) {
        int px = snake[i].x * CELL, py = TOP + snake[i].y * CELL;
        if (i == 0) oled.fillRect(px, py, CELL, CELL, SSD1306_WHITE);
        else oled.fillRect(px, py, CELL - 1, CELL - 1, SSD1306_WHITE);
      }
      oled.drawRect(food.x * CELL, TOP + food.y * CELL, CELL, CELL, SSD1306_WHITE);
    } else {
      bool blink = now < invUntil && ((now / 100) % 2);
      if (!blink) oled.fillTriangle((int)shipX, 63, (int)shipX + 4, 56, (int)shipX + 8, 63, SSD1306_WHITE);
      for (auto &b : bullets) if (b.on) oled.drawFastVLine((int)b.x, (int)b.y, 3, SSD1306_WHITE);
      for (auto &e : enemies) if (e.on) {
        int x = e.x, y = e.y;
        oled.fillRect(x + 1, y, 5, 3, SSD1306_WHITE);
        oled.drawPixel(x, y + 3, SSD1306_WHITE); oled.drawPixel(x + 6, y + 3, SSD1306_WHITE);
        oled.drawPixel(x + 2, y + 4, SSD1306_WHITE); oled.drawPixel(x + 4, y + 4, SSD1306_WHITE);
      }
    }
    if (state == PAUSE) {
      oled.fillRect(30, 26, 68, 16, SSD1306_BLACK); oled.drawRect(30, 26, 68, 16, SSD1306_WHITE);
      textAt(49, 30, "PAUSE");
    } else if (state == OVER) {
      oled.fillRect(14, 18, 100, 34, SSD1306_BLACK); oled.drawRect(14, 18, 100, 34, SSD1306_WHITE);
      textAt(37, 22, "GAME OVER");
      textAt(34, 32, "SKOR " + String(score));
      textAt(20, 42, "A: ULANG B: MENU");
    }
  }
  oled.display();
}

// ---------- Status ke HP ----------
void pushState() {
  if (!clients) return;
  const char* st = state == MENU ? "menu" : state == PLAY ? "play" : state == PAUSE ? "pause" : "over";
  uint8_t g = (state == MENU) ? menuSel : game;
  String j = String("{\"g\":\"") + (g == 0 ? "SNAKE" : "SHOOTER") + "\",\"st\":\"" + st +
             "\",\"s\":" + String(state == MENU ? 0 : score) + ",\"h\":" + String(g == 0 ? hiSnake : hiShoot) +
             ",\"l\":" + String(lives) + ",\"snd\":" + String(sound ? 1 : 0) + "}";
  if (j != lastJson) { lastJson = j; ws.broadcastTXT(j); }   // kirim hanya bila berubah
}

void onWsEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      clients++; lastJson = ""; digitalWrite(PIN_LED_G, HIGH); beep(2000, 30);
      break;
    case WStype_DISCONNECTED:
      if (num < 8) clientMask[num] = 0;
      if (clients) clients--;
      if (!clients) digitalWrite(PIN_LED_G, LOW);
      recomputeHeld();
      break;
    case WStype_TEXT:
      if (length > 2 && payload[0] == 'm' && payload[1] == ':' && num < 8) {
        char buf[8]; size_t n = min(length - 2, (size_t)7);
        memcpy(buf, payload + 2, n); buf[n] = 0;
        clientMask[num] = (uint8_t)(atoi(buf) & 0x7F);
        recomputeHeld();
      }
      break;
    default: break;
  }
}

// ---------- Halaman gamepad (disajikan dari flash) ----------
const char PAGE[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html lang="id"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<meta name="theme-color" content="#0E1117"><title>ESP32 Arcade Gamepad</title>
<style>
*{box-sizing:border-box;margin:0;padding:0;-webkit-tap-highlight-color:transparent;user-select:none;-webkit-user-select:none}
html,body{height:100%;background:#0E1117;color:#E8ECF2;font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;overflow:hidden;touch-action:none}
.pad{height:100%;display:grid;grid-template-columns:1fr 1.15fr 1fr;align-items:center;gap:2vw;padding:4vh 4vw}
.dpad{justify-self:center;width:min(52vh,30vw);aspect-ratio:1;border-radius:50%;background:#1A1F29;position:relative;box-shadow:inset 0 0 0 2px #262D3A,0 8px 24px rgba(0,0,0,.4)}
.dpad i{position:absolute;width:34%;height:34%;border-radius:18%;background:#2A3242;display:grid;place-items:center;color:#8C96A8;font-style:normal;font-size:min(6vh,4vw);transition:background .06s,color .06s}
.dpad .u{left:33%;top:4%}.dpad .d{left:33%;bottom:4%}.dpad .l{left:4%;top:33%}.dpad .r{right:4%;top:33%}
.dpad i.on{background:#2F6BFF;color:#fff}
.mid{display:flex;flex-direction:column;align-items:center;gap:2.4vh}
.scr{width:100%;background:#151A22;border:1.5px solid #262D3A;border-radius:14px;padding:1.6vh 1.6vw;text-align:center}
.st{font-size:min(4vh,2vw);color:#8C96A8;display:flex;align-items:center;justify-content:center;gap:6px}
.st b{width:9px;height:9px;border-radius:50%;background:#FF5C5C;display:inline-block}.st b.ok{background:#2FBF71}
.gn{font-weight:800;letter-spacing:.08em;font-size:min(6.6vh,3.2vw);margin:.6vh 0}
.row{display:flex;justify-content:center;gap:3vw;font-size:min(4.6vh,2.3vw);color:#C9D1DD}
.row span em{font-style:normal;color:#FF8A2B;font-weight:700}
.start,.fs{border:0;border-radius:999px;font-weight:800;letter-spacing:.12em;cursor:pointer}
.start{background:#2A3242;color:#E8ECF2;padding:2.2vh 6vw;font-size:min(4.4vh,2.2vw)}
.start.on{background:#FF8A2B;color:#1A1206}
.fs{background:none;color:#8C96A8;border:1px solid #2A3242;padding:1.2vh 2.6vw;font-size:min(3.4vh,1.7vw)}
.ab{justify-self:center;position:relative;width:min(56vh,30vw);aspect-ratio:1.15}
.ab button{position:absolute;width:46%;aspect-ratio:1;border-radius:50%;border:0;font-weight:900;font-size:min(8vh,4.4vw);color:#fff;box-shadow:0 6px 0 rgba(0,0,0,.35);transition:transform .05s}
.ab .a{right:0;top:4%;background:#E5484D}.ab .b{left:0;bottom:4%;background:#2F6BFF}
.ab button.on{transform:translateY(4px);box-shadow:0 2px 0 rgba(0,0,0,.35);filter:brightness(1.15)}
.rot{display:none;position:fixed;inset:0;background:#0E1117;align-items:center;justify-content:center;text-align:center;padding:30px;font-size:18px;color:#C9D1DD;z-index:9}
@media (orientation:portrait) and (max-width:700px){.rot{display:flex}}
</style></head>
<body>
<div class="pad">
  <div class="dpad" id="dpad"><i class="u">▲</i><i class="l">◀</i><i class="r">▶</i><i class="d">▼</i></div>
  <div class="mid">
    <div class="scr">
      <div class="st"><b id="dot"></b><span id="st">Menghubungkan…</span></div>
      <div class="gn" id="gn">ESP32 ARCADE</div>
      <div class="row"><span>Skor <em id="sc">0</em></span><span>Top <em id="hi">0</em></span><span id="lv"></span><span id="snd">🔊</span></div>
    </div>
    <button class="start" id="start">START</button>
    <button class="fs" id="fs">LAYAR PENUH</button>
  </div>
  <div class="ab"><button class="b" id="bb">B</button><button class="a" id="ba">A</button></div>
</div>
<div class="rot">Putar HP ke posisi landscape ↻</div>
<script>
(function(){
var BIT={u:1,d:2,l:4,r:8,a:16,b:32,s:64},touch={},keys=0,sent=-1,link;
function mask(){var m=keys;for(var k in touch)m|=touch[k];return m}
function send(force){var m=mask();paint(m);if(m!==sent||force){sent=m;link.send('m:'+m)}}
function paint(m){var q=function(s){return document.querySelector(s)};
  q('.dpad .u').classList.toggle('on',!!(m&1));q('.dpad .d').classList.toggle('on',!!(m&2));q('.dpad .l').classList.toggle('on',!!(m&4));q('.dpad .r').classList.toggle('on',!!(m&8));
  q('#ba').classList.toggle('on',!!(m&16));q('#bb').classList.toggle('on',!!(m&32));q('#start').classList.toggle('on',!!(m&64))}
function buzz(p){if(navigator.vibrate)try{navigator.vibrate(p)}catch(e){}}
function status(ok,t){document.getElementById('dot').className=ok?'ok':'';document.getElementById('st').textContent=t}
function show(d){if(d.ev){buzz(d.ev==='hit'?[60,40,60]:d.ev==='over'?300:25);return}
  var n={SNAKE:'SNAKE',SHOOTER:'SPACE SHOOTER'}[d.g]||d.g,s={menu:'MENU',pause:'PAUSE',over:'GAME OVER'}[d.st];
  document.getElementById('gn').textContent=s?(d.st==='menu'?n:s):n;
  document.getElementById('sc').textContent=d.s;document.getElementById('hi').textContent=d.h;
  document.getElementById('lv').textContent=(d.g==='SHOOTER'&&d.st!=='menu')?'♥'.repeat(d.l||0):'';
  document.getElementById('snd').textContent=d.snd?'🔊':'🔇'}
// Transport: WebSocket ke ESP32, atau postMessage saat dijalankan di simulasi
if(window.parent!==window&&window.name==='sim'){
  link={send:function(t){parent.postMessage({arcade:t},'*')}};
  addEventListener('message',function(e){if(e.data&&e.data.arcadeState)show(e.data.arcadeState)});
  status(true,'Simulasi tersambung');setTimeout(function(){send(true)},50);
}else{
  var ws=null,q=[];
  link={send:function(t){if(ws&&ws.readyState===1)ws.send(t)}};
  (function connect(){ws=new WebSocket('ws://'+location.hostname+':81/');
    ws.onopen=function(){status(true,'Terhubung ke ESP32');send(true)};
    ws.onmessage=function(e){try{show(JSON.parse(e.data))}catch(x){}};
    ws.onclose=function(){status(false,'Terputus, menyambung ulang…');setTimeout(connect,1000)};
    ws.onerror=function(){try{ws.close()}catch(x){}}})();
}
setInterval(function(){send(true)},1000);
// D-pad: satu area sentuh, arah dari posisi jari terhadap titik tengah
var dp=document.getElementById('dpad');
function dirAt(e){var r=dp.getBoundingClientRect(),x=e.clientX-r.left-r.width/2,y=e.clientY-r.top-r.height/2;
  if(Math.hypot(x,y)<r.width*.12)return 0;return Math.abs(x)>Math.abs(y)?(x<0?BIT.l:BIT.r):(y<0?BIT.u:BIT.d)}
function bindArea(el,fn){
  el.addEventListener('pointerdown',function(e){e.preventDefault();el.setPointerCapture(e.pointerId);touch[e.pointerId]=fn(e);buzz(12);send()});
  el.addEventListener('pointermove',function(e){if(e.pointerId in touch){var v=fn(e);if(v!==touch[e.pointerId]){touch[e.pointerId]=v;send()}}});
  ['pointerup','pointercancel','lostpointercapture'].forEach(function(t){el.addEventListener(t,function(e){if(e.pointerId in touch){delete touch[e.pointerId];send()}})})}
bindArea(dp,dirAt);
bindArea(document.getElementById('ba'),function(){return BIT.a});
bindArea(document.getElementById('bb'),function(){return BIT.b});
bindArea(document.getElementById('start'),function(){return BIT.s});
// Semua tombol dilepas saat halaman disembunyikan
function release(){touch={};keys=0;send(true)}
document.addEventListener('visibilitychange',function(){if(document.hidden)release()});addEventListener('blur',release);
// Keyboard untuk pengujian dari laptop
var KM={ArrowUp:1,KeyW:1,ArrowDown:2,KeyS:2,ArrowLeft:4,KeyA:4,ArrowRight:8,KeyD:8,KeyZ:16,KeyX:32,Enter:64};
addEventListener('keydown',function(e){var b=KM[e.code];if(b){e.preventDefault();keys|=b;send()}});
addEventListener('keyup',function(e){var b=KM[e.code];if(b){keys&=~b;send()}});
document.getElementById('fs').onclick=function(){var d=document.documentElement;
  (d.requestFullscreen?d.requestFullscreen():Promise.reject()).then(function(){if(screen.orientation&&screen.orientation.lock)screen.orientation.lock('landscape').catch(function(){})}).catch(function(){})};
})();
</script>
</body></html>
)rawhtml";

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED_G, OUTPUT); pinMode(PIN_LED_R, OUTPUT);
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(800000);                                   // frame I2C lebih cepat
  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) Serial.println("OLED tidak terdeteksi di 0x3C");
  oled.clearDisplay(); oled.setTextSize(1);
  textAt(28, 20, "ESP32 ARCADE"); textAt(10, 36, "MENGHUBUNGKAN WIFI"); oled.display();

  prefs.begin("arcade", false);                            // highscore & suara di NVS
  hiSnake = prefs.getUShort("hs", 0);
  hiShoot = prefs.getUShort("hx", 0);
  sound   = prefs.getBool("snd", true);
  randomSeed(esp_random());

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                                    // matikan power-save: latensi lebih rendah
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) { delay(250); Serial.print('.'); }
  if (WiFi.status() == WL_CONNECTED) {
    ipStr = WiFi.localIP().toString();
  } else {                                                 // gagal 15 detik: buat hotspot sendiri
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    ipStr = WiFi.softAPIP().toString();
    Serial.printf("\nHotspot %s aktif\n", AP_SSID);
  }
  Serial.printf("\nBuka http://%s di browser HP\n", ipStr.c_str());
  if (MDNS.begin("esp32game")) MDNS.addService("http", "tcp", 80);

  server.on("/", []() { server.send(200, "text/html", PAGE); });
  server.onNotFound([]() { server.sendHeader("Location", "/"); server.send(302, "text/plain", ""); });
  server.begin();
  ws.begin();
  ws.onEvent(onWsEvent);
}

void loop() {                                              // tanpa delay()
  server.handleClient();
  ws.loop();
  uint32_t now = millis();
  if (now - lastFrame >= FRAME_MS) { lastFrame = now; updateFrame(now); render(now); }
  if (now - lastPush >= PUSH_MS) { lastPush = now; pushState(); }
}
