#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
****************************************************************
 * ФАЙЛ:        audio_assets_w25q128/flash_packer_tool.py       *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-010)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.6.0-AUDIO-PACKER (Пакувальник для W25Q128)  *
 * СПІВДРУЖНІСТЬ: Козак =GrafBorisfen= & AI Engineering Council  *
 * ПРИСТРІЙ:    Winbond W25Q128 (16 МБ SPI Flash) -> DAC1 PA5   *
 * ПРИЗНАЧЕННЯ: Збірка папки WAV-фраз (8 кГц, моно) у єдиний   *
 *              бінарний образ w25q128_voice_pack.bin із        *
 *              таблицею адрес кліпів на початку пам'яті.       *
 * РЕМАРКА:     Індекси кліпів збігаються з magnate_voice_odo.c*
 ****************************************************************
"""

import os
import struct
import wave

WAV_DIR = "voice_clips_8khz_pcm"
OUT_BIN = "w25q128_voice_pack.bin"
OUT_HDR = "voice_flash_map.h"
MAX_CLIPS = 64
HEADER_SIZE = MAX_CLIPS * 8  # 64 записи * (offset 4B + len 4B)

# Карта індексів кліпів (відповідає magnate_voice_odo.c)
CLIP_NAMES = {
    1:  "01_system_armed.wav",      # Система на охороні
    2:  "02_system_unlocked.wav",   # Систему активовано
    3:  "03_mode_eco.wav",          # Режим Еко
    4:  "04_mode_sport.wav",        # Режим Спорт
    5:  "05_cruise_on.wav",         # Автокруїз зафіксовано
    6:  "06_abs_slippery.wav",      # Увага, слизька дорога
    7:  "07_tcs_active.wav",        # Спрацював антибукс
    8:  "08_coil_dry_on.wav",       # Просушка обмоток
    11: "11_err01_hall.wav",        # Помилка 1: Холли
    12: "12_err02_throttle.wav",    # Помилка 2: Ручка газу
    13: "13_err03_motor_hot.wav",   # Помилка 3: Перегрів мотора
    14: "14_err04_mosfet_hot.wav",  # Помилка 4: Перегрів ключів
    15: "15_err05_overcurr.wav",    # Помилка 5: Відсікання струму
    16: "16_err06_bat_low.wav",     # Помилка 6: Розряд АКБ
    17: "17_err07_curr_sens.wav",   # Помилка 7: Датчик струму
    18: "18_err08_wifi_lost.wav",   # Помилка 8: Втрата Wi-Fi
    21: "21_speed_10.wav",          # Десять кілометрів
    22: "22_speed_20.wav",          # Двадцять
    23: "23_speed_30.wav",          # Тридцять
    24: "24_speed_40.wav",          # Сорок
    25: "25_speed_50.wav",          # П'ятдесят
    26: "26_speed_60.wav",          # Шістдесят
    27: "27_speed_70.wav",          # Сімдесят
    28: "28_speed_80.wav",          # Вісімдесят
    29: "29_speed_90.wav",          # Дев'яносто
    30: "30_speed_100.wav",         # Сто кілометрів
    35: "35_odo_km_passed.wav"      # Пройдено кілометрів
}


def read_wav_pcm12(path):
    """Читає WAV (8 кГц, 16-біт моно) і пакує у 12-біт DAC."""
    with wave.open(path, "rb") as wf:
        if wf.getnchannels() != 1 or wf.getframerate() != 8000:
            raise ValueError(f"{path}: потрібен 8000 Гц Моно!")
        raw = wf.readframes(wf.getnframes())
        samples = struct.unpack(f"<{len(raw)//2}h", raw)
        out = bytearray()
        for s in samples:
            u12 = (s + 32768) >> 4  # Перетворення у 0..4095
            out.extend(struct.pack("<H", u12 & 0x0FFF))
        return bytes(out)


def build_flash_image():
    if not os.path.exists(WAV_DIR):
        os.makedirs(WAV_DIR)
        print(f"Створено папку {WAV_DIR}. Покладіть туди WAV!")

    table = [(0, 0)] * MAX_CLIPS
    payload = bytearray()
    curr_offset = HEADER_SIZE

    for idx, fname in sorted(CLIP_NAMES.items()):
        fpath = os.path.join(WAV_DIR, fname)
        if os.path.exists(fpath):
            pcm = read_wav_pcm12(fpath)
            table[idx] = (curr_offset, len(pcm))
            payload.extend(pcm)
            curr_offset += len(pcm)
            print(f"[OK] Кліп #{idx:02d}: {fname} ({len(pcm)} Б)")
        else:
            print(f"[--] Пропущено #{idx:02d}: немає {fname}")

    with open(OUT_BIN, "wb") as f_bin:
        for off, length in table:
            f_bin.write(struct.pack("<II", off, length))
        f_bin.write(payload)

    with open(OUT_HDR, "w", encoding="utf-8") as f_hdr:
        f_hdr.write("#ifndef VOICE_FLASH_MAP_H\n")
        f_hdr.write("#define VOICE_FLASH_MAP_H\n")
        f_hdr.write(f"#define VOICE_BIN_BYTES {curr_offset}UL\n")
        f_hdr.write("#endif\n")

    print(f"\nГОТОВО! Образ {OUT_BIN}: {curr_offset} байт.")


if __name__ == "__main__":
    build_flash_image()
