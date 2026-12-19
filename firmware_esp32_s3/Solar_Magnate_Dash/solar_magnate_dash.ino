/****************************************************************
 * ФАЙЛ:        Solar_Magnate_Dash/solar_magnate_dash.ino       *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-009)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.6.0-TRILINGUAL (UA / EN / ES + АКБ + Drag)   *
 * СПІВДРУЖНІСТЬ: Козак =GrafBorisfen= & AI Engineering Council  *
 * ПРИСТРІЙ:    ESP32-S3 (RX=GPIO18, TX=GPIO17, 921600 бод)     *
 * ПРИЗНАЧЕННЯ: Тримовний веб-пульт (Українська/English/Español)*
 *              на 192.168.4.1: спідометр, кулонометр АКБ,      *
 *              диностенд 0-60/0-100, просушка після дощу.      *
 * РЕМАРКА:     Маркер синхронізації UART1: 0x5474 (<=65 зн.).  *
 ****************************************************************/

#include <WiFi.h>
#include <WebServer.h>

#define RX_PIN_G474   18
#define TX_PIN_G474   17

typedef struct __attribute__((packed)) {
    uint16_t magic;
    uint16_t v_bat_mv;
    int32_t  i_bat_ma;
    uint16_t rpm_wheel;
    int8_t   t_motor_c;
    int8_t   t_board_c;
    uint16_t rem_mah;
    uint16_t used_mah;
    uint16_t regen_mah;
    uint16_t used_wh;
    uint8_t  soh_pct;
    uint8_t  est_range_km;
    uint16_t t_0_60_ms;
    uint16_t t_0_100_ms;
    int8_t   pitch_deg;
    uint8_t  err_code;
    uint32_t odo_m;
} Magnate_Telemetry_t;

Magnate_Telemetry_t tel = {0};
WebServer server(80);

const char HTML_APP[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SOLAR MAGNATE 72V PRO</title><style>
body{background:#090d16;color:#f1f5f9;font-family:sans-serif;
margin:0;padding:10px;text-align:center}
.top{display:flex;justify-content:space-between;
align-items:center;max-width:380px;margin:0 auto 6px}
.lbtn{background:#1e293b;border:1px solid #38bdf8;
color:#38bdf8;padding:5px 10px;border-radius:6px;
font-weight:bold;width:auto}
.box{background:#131b2e;border:1px solid #26334d;margin:8px auto;
border-radius:12px;padding:10px;max-width:380px}
.spd{font-size:48px;font-weight:bold;color:#38bdf8;line-height:1}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:6px;
font-size:13px;text-align:left;margin-top:6px}
.val{font-weight:bold;color:#4ade80;float:right}
button{width:48%;padding:11px;margin:4px 1%;border:none;
border-radius:8px;font-weight:bold;color:#fff;cursor:pointer}
.b-red{background:#dc2626}.b-blu{background:#0284c7}
.b-org{background:#d97706}.b-grn{background:#16a34a}
</style></head><body>
<div class="top"><b id="t_hdr">СУПЕРЕЛЕКТРОБАЙК МАГНАТА</b>
<button class="lbtn" id="lbtn" onclick="nextLang()">UA</button>
</div>
<div class="box"><div class="spd" id="spd">0</div>
<small><span id="t_unit">КМ/ГОД</span> | <span id="t_odo">ОДО</span>:
<span id="odo">0.0</span> км</small>
<div class="grid">
<div><span id="t_60">0-60 км/г</span>:<span class="val" id="t60">--</span></div>
<div><span id="t_100">0-100 км/г</span>:<span class="val" id="t100">--</span></div>
<div><span id="t_tm">Мотор QS</span>:<span class="val" id="tm">25°C</span></div>
<div><span id="t_tb">Ключі</span>:<span class="val" id="tb">25°C</span></div>
</div></div>
<div class="box"><b id="t_bat">БАТАРЕЯ (ДО / В ДОРОЗІ / ПІСЛЯ)</b>
<div class="grid">
<div><span id="t_vb">Напруга</span>:<span class="val" id="vb">72.0В</span></div>
<div><span id="t_rem">Залишок</span>:<span class="val" id="rem">32.0Аг</span></div>
<div><span id="t_usd">Витрата</span>:<span class="val" id="usd">0.0Аг</span></div>
<div><span id="t_reg">Реген (+)</span>:<span class="val" id="reg">0.0Аг</span></div>
<div><span id="t_wh">Енергія</span>:<span class="val" id="wh">0 Втг</span></div>
<div><span id="t_rng">Запас ходу</span>:<span class="val" id="rng">85 км</span></div>
<div><span id="t_soh">Здоров'я</span>:<span class="val" id="soh">100%</span></div>
<div><span id="t_ib">Струм АКБ</span>:<span class="val" id="ib">0.0А</span></div>
</div></div>
<div class="box">
<button class="b-grn" id="b1" onclick="cmd(1)">СТАРТ / UNLOCK</button>
<button class="b-red" id="b2" onclick="cmd(2)">ЗАМОК + СИРЕНА</button>
<button class="b-blu" id="b3" onclick="cmd(3)">ECO / SPORT</button>
<button class="b-org" id="b4" onclick="cmd(4)">ПРОСУШКА (ДОЩ)</button>
</div><script>
const L={
ua:{c:'UA',hdr:'СУПЕРЕЛЕКТРОБАЙК МАГНАТА',unit:'КМ/ГОД',odo:'ОДО',
s60:'0-60 км/г',s100:'0-100 км/г',tm:'Мотор QS',tb:'Ключі',
bat:'БАТАРЕЯ (ДО / В ДОРОЗІ / ПІСЛЯ)',vb:'Напруга',rem:'Залишок',
usd:'Витрата',reg:'Реген (+)',wh:'Енергія',rng:'Запас ходу',
soh:"Здоров'я",ib:'Струм АКБ',b1:'СТАРТ / UNLOCK',
b2:'ЗАМОК + СИРЕНА',b3:'ECO / SPORT',b4:'ПРОСУШКА (ДОЩ)'},
en:{c:'EN',hdr:'SOLAR MAGNATE SUPERBIKE',unit:'KM/H',odo:'ODO',
s60:'0-60 km/h',s100:'0-100 km/h',tm:'Motor QS',tb:'MOSFETs',
bat:'BATTERY (PRE / LIVE / POST RIDE)',vb:'Voltage',rem:'Remain',
usd:'Used Cap',reg:'Regen (+)',wh:'Energy',rng:'Est Range',
soh:'Bat SOH',ib:'Bat Curr',b1:'START / UNLOCK',
b2:'LOCK + SIREN',b3:'ECO / SPORT',b4:'COIL DRY (RAIN)'},
es:{c:'ES',hdr:'SUPERMOTO MAGNATE SOLAR',unit:'KM/H',odo:'ODO',
s60:'0-60 km/h',s100:'0-100 km/h',tm:'Motor QS',tb:'Placas',
bat:'BATERÍA (ANTES / RUTA / DESPUÉS)',vb:'Voltaje',rem:'Restante',
usd:'Gastado',reg:'Regen (+)',wh:'Energía',rng:'Autonomía',
soh:'Salud SOH',ib:'Corriente',b1:'ARRANCAR / ABRIR',
b2:'BLOQUEO + SIRENA',b3:'ECO / SPORT',b4:'SECAR BOBINAS'}
};
let cur=localStorage.getItem('sm_lang')||'ua';
function applyLang(){
const d=L[cur]||L.ua;lbtn.innerText=d.c;t_hdr.innerText=d.hdr;
t_unit.innerText=d.unit;t_odo.innerText=d.odo;t_60.innerText=d.s60;
t_100.innerText=d.s100;t_tm.innerText=d.tm;t_tb.innerText=d.tb;
t_bat.innerText=d.bat;t_vb.innerText=d.vb;t_rem.innerText=d.rem;
t_usd.innerText=d.usd;t_reg.innerText=d.reg;t_wh.innerText=d.wh;
t_rng.innerText=d.rng;t_soh.innerText=d.soh;t_ib.innerText=d.ib;
b1.innerText=d.b1;b2.innerText=d.b2;b3.innerText=d.b3;b4.innerText=d.b4;
}
function nextLang(){
cur=(cur==='ua')?'en':(cur==='en'?'es':'ua');
localStorage.setItem('sm_lang',cur);applyLang();
}
applyLang();
function cmd(c){fetch('/cmd?c='+c);}
setInterval(()=>{fetch('/api').then(r=>r.json()).then(d=>{
spd.innerText=d.spd;odo.innerText=d.odo;t60.innerText=d.t60;
t100.innerText=d.t100;tm.innerText=d.tm+'°C';
tb.innerText=d.tb+'°C';vb.innerText=d.vb+'V';
rem.innerText=d.rem+'Ah';usd.innerText=d.usd+'Ah';
reg.innerText=d.reg+'Ah';wh.innerText=d.wh+'Wh';
rng.innerText=d.rng+'km';soh.innerText=d.soh+'%';
ib.innerText=d.ib+'A';});},200);
</script></body></html>)rawliteral";

void handleApi() {
    uint8_t spd = (tel.rpm_wheel * 2035UL * 60UL) / 1000000UL;
    String j = "{\"spd\":" + String(spd) +
               ",\"odo\":" + String(tel.odo_m / 1000.0, 1) +
               ",\"t60\":" + String(tel.t_0_60_ms / 1000.0, 2) +
               ",\"t100\":" + String(tel.t_0_100_ms / 1000.0, 2) +
               ",\"tm\":" + String(tel.t_motor_c) +
               ",\"tb\":" + String(tel.t_board_c) +
               ",\"vb\":" + String(tel.v_bat_mv / 1000.0, 1) +
               ",\"rem\":" + String(tel.rem_mah / 1000.0, 1) +
               ",\"usd\":" + String(tel.used_mah / 1000.0, 2) +
               ",\"reg\":" + String(tel.regen_mah / 1000.0, 2) +
               ",\"wh\":" + String(tel.used_wh) +
               ",\"rng\":" + String(tel.est_range_km) +
               ",\"soh\":" + String(tel.soh_pct) +
               ",\"ib\":" + String(tel.i_bat_ma / 1000.0, 1) + "}";
    server.send(200, "application/json", j);
}

void setup() {
    tel.magic = 0x5474; tel.soh_pct = 100;
    Serial1.begin(921600, SERIAL_8N1, RX_PIN_G474, TX_PIN_G474);
    WiFi.softAP("SOLAR-MAGNATE-474", "12345678");
    server.on("/", [](){ server.send(200,"text/html",HTML_APP); });
    server.on("/api", handleApi);
    server.on("/cmd", [](){
        uint8_t c = (uint8_t)server.arg("c").toInt();
        Serial1.write(0xA0 | (c & 0x0F));
        server.send(200, "text/plain", "OK");
    });
    server.begin();
}

void loop() {
    server.handleClient();
    if (Serial1.available() >= (int)sizeof(Magnate_Telemetry_t)) {
        if (Serial1.peek() == 0x74) {
            Magnate_Telemetry_t rx;
            Serial1.readBytes((uint8_t*)&rx, sizeof(rx));
            if (rx.magic == 0x5474) tel = rx;
        } else {
            Serial1.read();
        }
    }
}
