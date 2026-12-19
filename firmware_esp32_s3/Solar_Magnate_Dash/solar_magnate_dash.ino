/****************************************************************
 * ФАЙЛ:        Solar_Magnate_Dash/solar_magnate_dash.ino       *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-018)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v5.1.0-GPS-SD (UA/EN/ES + microSD + GPS Карта)  *
 *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    ESP32-S3 (UART1 GPIO18/17 + вбудований SD слот) *
 * ПРИЗНАЧЕННЯ: Чорна скринька на microSD (/magnate_blackbox.csv)*
 *              та веб-приборка з GPS-картою (Схема/Супутник).  *
 * РЕМАРКА:     Стандарт <= 65 знаків у рядку.                  *
 ****************************************************************/

#include <WiFi.h>
#include <WebServer.h>
#include <FS.h>
#include <SD.h>

#define RX_PIN_G474   18
#define TX_PIN_G474   17
#define SD_CS_PIN     10  /* Піновий CS вбудованого слота SD */
bool   sd_ready = false;
String last_lat = "0.000000";
String last_lon = "0.000000";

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
bool sd_ready = false;
String last_gps = "0.000000,0.000000";

const char HTML_APP[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SOLAR MAGNATE 72V v5.1</title>
<link rel="stylesheet" href="https://unpkg.com"/>
<script src="https://unpkg.com"></script>
<style>
body{background:#090d16;color:#f1f5f9;font-family:sans-serif;
margin:0;padding:8px;text-align:center}
.top{display:flex;justify-content:space-between;
align-items:center;max-width:400px;margin:0 auto 6px}
.lbtn{background:#1e293b;border:1px solid #38bdf8;
color:#38bdf8;padding:5px 10px;border-radius:6px;
font-weight:bold;width:auto}
.tabs{display:flex;max-width:400px;margin:0 auto 6px;gap:4px}
.tab{flex:1;padding:8px;background:#1e293b;border:none;
color:#94a3b8;border-radius:8px;font-weight:bold}
.tab.act{background:#0284c7;color:#fff}
.box{background:#131b2e;border:1px solid #26334d;margin:6px auto;
border-radius:12px;padding:10px;max-width:400px}
.spd{font-size:46px;font-weight:bold;color:#38bdf8;line-height:1}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:6px;
font-size:13px;text-align:left;margin-top:6px}
.val{font-weight:bold;color:#4ade80;float:right}
button.cbtn{width:48%;padding:10px;margin:3px 1%;border:none;
border-radius:8px;font-weight:bold;color:#fff}
.b-red{background:#dc2626}.b-blu{background:#0284c7}
.b-org{background:#d97706}.b-grn{background:#16a34a}
.b-pur{background:#7c3aed;width:98%}
#map{height:270px;border-radius:10px;margin-top:6px}
</style></head><body>
<div class="top"><b id="t_hdr">СУПЕРЕЛЕКТРОБАЙК МАГНАТА</b>
<button class="lbtn" id="lbtn" onclick="nextLang()">UA</button>
</div>
<div class="tabs">
<button class="tab act" id="tb1" onclick="showTab(1)">ПРИБОРКА</button>
<button class="tab" id="tb2" onclick="showTab(2)">GPS КАРТА</button>
</div>
<div id="p1">
<div class="box"><div class="spd" id="spd">0</div>
<small><span id="t_unit">КМ/ГОД</span> | <span id="t_odo">ОДО</span>:
<span id="odo">0.0</span> км | SD:<span id="sd">OK</span></small>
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
<button class="cbtn b-grn" id="b1" onclick="cmd(1)">СТАРТ / UNLOCK</button>
<button class="cbtn b-red" id="b2" onclick="cmd(2)">ЗАМОК + СИРЕНА</button>
<button class="cbtn b-blu" id="b3" onclick="cmd(3)">ECO / SPORT</button>
<button class="cbtn b-org" id="b4" onclick="cmd(4)">ПРОСУШКА (ДОЩ)</button>
<button class="cbtn b-pur" id="b5" onclick="cmd(5)">СЕРВІС-ТЕСТ ПЕРЕД ВИЇЗДОМ</button>
</div></div>
<div id="p2" style="display:none"><div class="box">
<button class="cbtn b-blu" id="m1" onclick="setLayer(0)">ДОРОЖНЯ СХЕМА</button>
<button class="cbtn b-grn" id="m2" onclick="setLayer(1)">СУПУТНИК</button>
<div id="map"></div>
<small>GPS: <span id="gpos">Пошук супутників...</span></small>
</div></div><script>
const L={
ua:{c:'UA',hdr:'СУПЕРЕЛЕКТРОБАЙК МАГНАТА',tb1:'ПРИБОРКА',tb2:'GPS КАРТА',
unit:'КМ/ГОД',odo:'ОДО',s60:'0-60 км/г',s100:'0-100 км/г',tm:'Мотор QS',
tb:'Ключі',bat:'БАТАРЕЯ (ДО / В ДОРОЗІ / ПІСЛЯ)',vb:'Напруга',
rem:'Залишок',usd:'Витрата',reg:'Реген (+)',wh:'Енергія',rng:'Запас ходу',
soh:"Здоров'я",ib:'Струм АКБ',b1:'СТАРТ / UNLOCK',b2:'ЗАМОК + СИРЕНА',
b3:'ECO / SPORT',b4:'ПРОСУШКА (ДОЩ)',b5:'СЕРВІС-ТЕСТ ПЕРЕД ВИЇЗДОМ',
m1:'ДОРОЖНЯ СХЕМА',m2:'СУПУТНИК'},
en:{c:'EN',hdr:'SOLAR MAGNATE SUPERBIKE',tb1:'DASHBOARD',tb2:'GPS MAP',
unit:'KM/H',odo:'ODO',s60:'0-60 km/h',s100:'0-100 km/h',tm:'Motor QS',
tb:'MOSFETs',bat:'BATTERY (PRE / LIVE / POST RIDE)',vb:'Voltage',
rem:'Remain',usd:'Used Cap',reg:'Regen (+)',wh:'Energy',rng:'Est Range',
soh:'Bat SOH',ib:'Bat Curr',b1:'START / UNLOCK',b2:'LOCK + SIREN',
b3:'ECO / SPORT',b4:'COIL DRY (RAIN)',b5:'PRE-RIDE SERVICE TEST',
m1:'ROAD MAP',m2:'SATELLITE'},
es:{c:'ES',hdr:'SUPERMOTO MAGNATE SOLAR',tb1:'TABLERO',tb2:'MAPA GPS',
unit:'KM/H',odo:'ODO',s60:'0-60 km/h',s100:'0-100 km/h',tm:'Motor QS',
tb:'Placas',bat:'BATERÍA (ANTES / RUTA / DESPUÉS)',vb:'Voltaje',
rem:'Restante',usd:'Gastado',reg:'Regen (+)',wh:'Energía',rng:'Autonomía',
soh:'Salud SOH',ib:'Corriente',b1:'ARRANCAR / ABRIR',b2:'BLOQUEO + SIRENA',
b3:'ECO / SPORT',b4:'SECAR BOBINAS',b5:'TEST DE SERVICIO PREVIO',
m1:'MAPA VIAL',m2:'SATÉLITE'}
};
let cur=localStorage.getItem('sm_lang')||'ua',map,osm,sat,trk,mrk;
function applyLang(){
const d=L[cur]||L.ua;lbtn.innerText=d.c;t_hdr.innerText=d.hdr;
tb1.innerText=d.tb1;tb2.innerText=d.tb2;t_unit.innerText=d.unit;
t_odo.innerText=d.odo;t_60.innerText=d.s60;t_100.innerText=d.s100;
t_tm.innerText=d.tm;t_tb.innerText=d.tb;t_bat.innerText=d.bat;
t_vb.innerText=d.vb;t_rem.innerText=d.rem;t_usd.innerText=d.usd;
t_reg.innerText=d.reg;t_wh.innerText=d.wh;t_rng.innerText=d.rng;
t_soh.innerText=d.soh;t_ib.innerText=d.ib;b1.innerText=d.b1;
b2.innerText=d.b2;b3.innerText=d.b3;b4.innerText=d.b4;
b5.innerText=d.b5;m1.innerText=d.m1;m2.innerText=d.m2;
}
function nextLang(){cur=(cur==='ua')?'en':(cur==='en'?'es':'ua');
localStorage.setItem('sm_lang',cur);applyLang();}
applyLang();
function showTab(n){
p1.style.display=(n===1)?'block':'none';
p2.style.display=(n===2)?'block':'none';
tb1.className=(n===1)?'tab act':'tab';
tb2.className=(n===2)?'tab act':'tab';
if(n===2&&!map&&window.L){
map=window.L.map('map').setView([18.68,-68.42],14);
osm=window.L.tileLayer('https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png').addTo(map);
sat=window.L.tileLayer('https://arcgisonline.com{z}/{y}/{x}');
trk=window.L.polyline([],{color:'#38bdf8',weight:4}).addTo(map);
mrk=window.L.marker([18.68,-68.42]).addTo(map);
}}
function setLayer(k){if(!map)return;
if(k===0){map.removeLayer(sat);osm.addTo(map);}
else{map.removeLayer(osm);sat.addTo(map);}}
if(navigator.geolocation){
navigator.geolocation.watchPosition(p=>{
let la=p.coords.latitude.toFixed(6),lo=p.coords.longitude.toFixed(6);
gpos.innerText=la+', '+lo;fetch('/gps?p='+la+','+lo);
if(map){mrk.setLatLng([la,lo]);trk.addLatLng([la,lo]);map.panTo([la,lo]);}
});}
function cmd(c){fetch('/cmd?c='+c);}
setInterval(()=>{fetch('/api').then(r=>r.json()).then(d=>{
spd.innerText=d.spd;odo.innerText=d.odo;sd.innerText=d.sd;
t60.innerText=d.t60;t100.innerText=d.t100;tm.innerText=d.tm+'°C';
tb.innerText=d.tb+'°C';vb.innerText=d.vb+'V';rem.innerText=d.rem+'Ah';
usd.innerText=d.usd+'Ah';reg.innerText=d.reg+'Ah';wh.innerText=d.wh+'Wh';
rng.innerText=d.rng+'km';soh.innerText=d.soh+'%';ib.innerText=d.ib+'A';
});},250);
</script></body></html>)rawliteral";

void logToSD() {
    if (!sd_ready) return;
    File f = SD.open("/magnate_blackbox.csv", FILE_APPEND);
    if (f) {
        uint8_t spd = (tel.rpm_wheel * 2035UL * 60UL) / 1000000UL;
        f.printf("%lu,%u,%.1f,%.1f,%d,%u,%s\n",
                 millis()/1000, spd, tel.v_bat_mv/1000.0,
                 tel.i_bat_ma/1000.0, tel.t_motor_c,
                 tel.used_mah, last_gps.c_str());
        f.close();
    }
}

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
               ",\"ib\":" + String(tel.i_bat_ma / 1000.0, 1) +
               ",\"sd\":" + String(sd_ready ? 1 : 0) + "}";
    server.send(200, "application/json", j);
}

void logRideToSD() {
    if (!sd_ready) return;
    File f = SD.open("/magnate_ride_log.csv", FILE_APPEND);
    if (f) {
        uint8_t spd = (tel.rpm_wheel * 2035UL * 60UL) / 1000000UL;
        f.printf("%lu,%u,%.1f,%.1f,%d,%d,%s,%s\n",
                 millis() / 1000UL, spd,
                 tel.v_bat_mv / 1000.0, tel.i_bat_ma / 1000.0,
                 tel.t_motor_c, tel.t_board_c,
                 last_lat.c_str(), last_lon.c_str());
        f.close();
    }
}

void setup() {
    tel.magic = 0x5474; tel.soh_pct = 100;
    Serial1.begin(921600, SERIAL_8N1, RX_PIN_G474, TX_PIN_G474);
    WiFi.softAP("SOLAR-MAGNATE-474", "12345678");

    if (SD.begin(SD_CS_PIN)) {
        sd_ready = true;
        if (!SD.exists("/magnate_ride_log.csv")) {
            File f = SD.open("/magnate_ride_log.csv", FILE_WRITE);
            if (f) {
                f.println("sec,kmh,vbat,ibat,tmot,tbrd,lat,lon");
                f.close();
            }
        }
    }

    server.on("/", [](){ server.send(200,"text/html",HTML_APP); });
    server.on("/api", handleApi);
    server.on("/gps", [](){
        if (server.hasArg("lat")) last_lat = server.arg("lat");
        if (server.hasArg("lon")) last_lon = server.arg("lon");
        server.send(200, "text/plain", "OK");
    });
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
    static uint32_t t_log = 0;
    if (millis() - t_log >= 1000UL) {
        t_log = millis();
        logRideToSD();
    }
}

