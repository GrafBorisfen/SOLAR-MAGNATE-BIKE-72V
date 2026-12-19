#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
****************************************************************
 * ФАЙЛ:        audio_assets_w25q128/generate_test_wavs.py     *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-011)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.6.0-WAV-GEN (Тестові WAV 8 кГц для PAM8403)  *
 *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    STM32G474 (DAC1 PA5) + W25Q128 + PAM8403 (3 Вт) *
 * ПРИЗНАЧЕННЯ: Генерація всіх 27 тестових WAV-файлів (8000 Гц,*
 *              16-біт моно) для миттєвої перевірки звуку на   *
 *              стенді перед записом живого голосу диктора.     *
 * РЕМАРКА:     Після запуску виконайте flash_packer_tool.py.   *
 ****************************************************************
"""

import math
import os
import struct
import wave

WAV_DIR = "voice_clips_8khz_pcm"
FS = 8000


def write_tone_wav(filepath, notes):
    """Записує послідовність нот (частота_Гц, тривалість_с)."""
    buf = bytearray()
    for freq, dur in notes:
        total = int(FS * dur)
        for i in range(total):
            if freq <= 0:
                val = 0
            else:
                env = min(1.0, i / 80.0, (total - i) / 80.0)
                s = math.sin(2.0 * math.pi * freq * i / FS)
                val = int(26000.0 * env * s)
            buf.extend(struct.pack("<h", val))

    with wave.open(filepath, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(FS)
        wf.writeframes(bytes(buf))


def main():
    os.makedirs(WAV_DIR, exist_ok=True)

    # 1. Сигнали режимів роботи (01..08)
    modes = {
        "01_system_armed.wav":    [(880, 0.12), (440, 0.22)],
        "02_system_unlocked.wav": [(440, 0.10), (660, 0.10),
                                   (880, 0.20)],
        "03_mode_eco.wav":        [(523, 0.18), (659, 0.18)],
        "04_mode_sport.wav":      [(523, 0.10), (784, 0.10),
                                   (1046, 0.22)],
        "05_cruise_on.wav":       [(784, 0.12), (0, 0.05),
                                   (784, 0.18)],
        "06_abs_slippery.wav":    [(1200, 0.08), (600, 0.08),
                                   (1200, 0.08)],
        "07_tcs_active.wav":      [(950, 0.15)],
        "08_coil_dry_on.wav":     [(330, 0.20), (440, 0.20),
                                   (550, 0.25)],
        "35_odo_km_passed.wav":   [(1046, 0.12), (1318, 0.20)],
    }
    for fname, seq in modes.items():
        write_tone_wav(os.path.join(WAV_DIR, fname), seq)

    # 2. Аварійні сигнали E-01..E-08 (11..18)
    for err_idx in range(1, 9):
        fname = f"{10 + err_idx:02d}_err{err_idx:02d}_alert.wav"
        seq = [(1500, 0.12), (0, 0.08), (1500, 0.12)]
        write_tone_wav(os.path.join(WAV_DIR, fname), seq)

    # 3. Озвучка кожних 10 км/год (21..30: кількість біпів = десятки)
    for dec in range(1, 11):
        fname = f"{20 + dec:02d}_speed_{dec * 10}.wav"
        seq = []
        for _ in range(dec):
            seq.append((1000, 0.07))
            seq.append((0, 0.06))
        write_tone_wav(os.path.join(WAV_DIR, fname), seq)

    print(f"ГОТОВО! Згенеровано 27 тестових WAV у {WAV_DIR}/")


if __name__ == "__main__":
    main()
