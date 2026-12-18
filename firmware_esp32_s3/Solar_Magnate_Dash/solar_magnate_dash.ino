/****************************************************************
 * ФАЙЛ:        Solar_Magnate_Dash/solar_magnate_dash.ino       *
 * ДАТА:        18.12.2026 (Редакція 2026-12-18-051)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.5.0-SOLAR-MAGNATE (Wi-Fi AP 192.168.4.1)     *
 * СПІВДРУЖНІСТЬ: Козак =GrafBorisfen= & AI Engineering Council  *
 * ПРИСТРІЙ:    ESP32-S3 (RX=GPIO18, TX=GPIO17, 921600 бод)     *
 * ПРИЗНАЧЕННЯ: Точка доступу "SOLAR-MAGNATE-474" та живий веб- *
 *              додаток на смартфон (маркер кадру 0x5474).      *
 ****************************************************************/

#include <WiFi.h>
#include <WebServer.h>

WebServer server(80);

void setup() {
    Serial1.begin(921600, SERIAL_8N1, 18, 17);
    WiFi.softAP("SOLAR-MAGNATE-474", "12345678");
    server.on("/", [](){
        server.send(200, "text/plain; charset=utf-8",
            "СуперЕлектроБайк Сонячного Магната ONLINE");
    });
    server.begin();
}

void loop() {
    server.handleClient();
}