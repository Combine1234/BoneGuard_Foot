# BoneGuard Foot — ESP32 + FSR402 ×11

โปรเจกต์อ่านแรงกดเท้าจาก FSR402 จำนวน 11 จุด ผ่าน CD74HC4067 16-channel analog multiplexer และ ESP32 แล้วแสดงผลแบบสดบนหน้าเว็บ BoneGuard ผ่าน USB Serial

ค่าที่แสดงเป็น **แรงกดสัมพัทธ์ 0–100%** สำหรับดูรูปแบบการลงน้ำหนัก ไม่ใช่แรงหน่วยนิวตันและไม่ใช่อุปกรณ์วินิจฉัยทางการแพทย์

## ภาพรวมระบบ

```text
FSR402 ×11 → CD74HC4067 (C0–C10) → ESP32 GPIO13 ADC
          → USB Serial JSON 115200 baud → Web Serial → จุดบนฝ่าเท้า
```

หน้าเว็บนำค่าทั้ง 11 จุดไปอัปเดตสี/ตัวเลขบนฝ่าเท้า พร้อมคำนวณ Center of Pressure, Balance Score, Gait Variability proxy และ Fall Risk ใหม่อัตโนมัติ

## โครงสร้างรีโป

```text
firmware/BoneGuardESP32/BoneGuardESP32.ino  โปรแกรม ESP32
web/BoneGuard-Sensor-Simulator.html         หน้าเว็บ standalone
tools/Start BoneGuard.cmd                   ตัวเปิดใช้งานบน Windows
tools/Start-BoneGuard.ps1                   local web server/launcher
LLM_CONTEXT.md                              รายละเอียดสำหรับ LLM/agent ที่รับช่วงต่อ
```

## อุปกรณ์

- ESP32 รุ่นคลาสสิก เช่น ESP32 Dev Module / ESP32-WROOM-32
- CD74HC4067 analog multiplexer
- FSR402 จำนวน 11 ตัว
- ตัวต้านทานสำหรับวงจรแบ่งแรงดัน แนะนำเริ่มต้นที่ 10 kΩ
- สาย USB ที่ส่งข้อมูลได้
- Arduino IDE 2.x พร้อมติดตั้ง `esp32 by Espressif Systems`
- Chrome หรือ Microsoft Edge ที่รองรับ Web Serial

## การต่อสาย

| ESP32 | CD74HC4067 | หน้าที่ |
|---|---|---|
| D15 / GPIO15 | S0 | บิตเลือกช่อง 0 |
| D2 / GPIO2 | S1 | บิตเลือกช่อง 1 |
| D4 / GPIO4 | S2 | บิตเลือกช่อง 2 |
| D5 / GPIO5 | S3 | บิตเลือกช่อง 3 |
| D13 / GPIO13 | SIG | สัญญาณอนาล็อกเข้า ESP32 |
| 3V3 | VCC | แหล่งจ่าย multiplexer |
| GND | GND, EN | กราวด์ร่วมและเปิดใช้งาน multiplexer |

ต่อ FSR ตามลำดับ C0 ถึง C10 ห้ามป้อนไฟ 5V เข้า SIG/GPIO13

วงจรแบ่งแรงดันแบบใช้อุปกรณ์น้อย:

```text
3.3V ── FSR ── Cn (ช่อง multiplexer)
                   |
            SIG ── 10 kΩ ── GND
```

ตัวต้านทาน 10 kΩ สามารถต่อที่ SIG เพียงตัวเดียวหลัง multiplexer ได้ หรือใช้วงจรแบ่งแรงดันแยกแต่ละช่องก่อนเข้า C0–C10 ก็ได้

## ลำดับตำแหน่งเซนเซอร์

| ช่อง | จุดบนหน้าเว็บ | ตำแหน่ง |
|---|---|---|
| C0–C3 | จุดที่ 1–4 | ปลายเท้า จากด้านในไปด้านนอก |
| C4–C7 | จุดที่ 5–8 | กลางเท้า จากด้านในไปด้านนอก |
| C8–C10 | จุดที่ 9–11 | ส้นเท้า |

## วิธีอัปโหลดโปรแกรม

### Arduino IDE

1. เปิด `firmware/BoneGuardESP32/BoneGuardESP32.ino`
2. เลือกบอร์ด `ESP32 Dev Module`
3. เลือกพอร์ตของบอร์ด เช่น `COM3`
4. ปิด Serial Monitor ถ้าเปิดอยู่
5. กด Upload
6. ระหว่างเปิดเครื่องหรือรีเซ็ต อย่าลงน้ำหนักบน FSR จนการตั้งศูนย์เริ่มต้นเสร็จ

### Arduino CLI

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/BoneGuardESP32
arduino-cli upload -p COM3 --fqbn esp32:esp32:esp32 firmware/BoneGuardESP32
```

## วิธีเปิดหน้าเว็บบน Windows

ดับเบิลคลิก:

```text
tools\Start BoneGuard.cmd
```

สคริปต์จะเปิด local web server ที่ `127.0.0.1` และเปิดหน้า BoneGuard ด้วย Chrome/Edge เนื่องจาก Web Serial ควรทำงานผ่าน localhost ไม่ควรเปิด HTML ด้วย `file://` โดยตรง

หากต้องการเริ่มเฉพาะ server สำหรับการทดสอบโดยไม่เปิดเบราว์เซอร์:

```powershell
& '.\tools\Start-BoneGuard.ps1' -NoBrowser
```

จากนั้น:

1. กด **เชื่อมต่อ COM3**
2. เลือกพอร์ต `USB-Enhanced-SERIAL CH9102` หรือพอร์ต ESP32 ของคุณ
3. ยกเท้าออกจากเซนเซอร์
4. กด **ตั้งศูนย์ขณะไม่ลงน้ำหนัก**
5. เริ่มกดหรือเหยียบ FSR ค่าจะปรากฏบน C0–C10 และบนจุดเท้า

เบราว์เซอร์บังคับให้ผู้ใช้เลือกพอร์ตเองอย่างน้อยหนึ่งครั้ง หน้าเว็บไม่สามารถข้ามหน้าต่างอนุญาตนี้ได้

## Serial protocol

ESP32 ส่ง JSON หนึ่ง object ต่อหนึ่งบรรทัดที่ 115200 baud ประมาณ 20 เฟรมต่อวินาที:

```json
{"type":"boneguard","values":[0,0,9,0,0,0,0,0,0,0,0],"raw":[0,0,379,0,0,0,3492,159,4095,0,0],"baseline":[0,0,146,0,0,0,3473,138,4095,0,0]}
```

- `values[0..10]` คือแรงกดสัมพัทธ์ 0–100% ของ C0–C10
- `raw[0..10]` คือ ADC 12-bit ก่อนแปลงค่า
- `baseline[0..10]` คือค่าศูนย์ล่าสุด
- ส่ง `ZERO\n` หรือ `TARE\n` ไปยัง ESP32 เพื่อตั้งศูนย์ใหม่

## การปรับความไว

แก้ค่าต่อไปนี้ในสเก็ตช์:

- `kPressIncreasesAdc`: เปลี่ยนเป็น `false` หากกดแล้วค่า ADC ลดลง
- `kAdcDeltaAtFullPressure`: ลดค่าเพื่อให้ไวขึ้น เพิ่มค่าเพื่อให้ขึ้น 100% ยากขึ้น
- `kNoiseFloor`: เพิ่มเมื่อมีสัญญาณรบกวนตอนยังไม่กด
- `kSmoothingAlpha`: เพิ่มเพื่อตอบสนองเร็วขึ้น ลดเพื่อให้ค่านิ่งขึ้น

หากต้องการหน่วยนิวตัน ต้องวางน้ำหนักอ้างอิงหลายค่า เก็บกราฟ ADC/Resistance เทียบกับแรง และ fit calibration curve สำหรับชุด FSR กับตัวต้านทานที่ใช้งานจริง

## แก้ปัญหาเบื้องต้น

- **ค่าค้าง 0:** ตรวจ VCC 3.3V, GND ร่วม, EN ต่อ GND, ลำดับ C0–C10 และตัวต้านทานแบ่งแรงดัน
- **ค่าค้าง 4095:** แรงดัน SIG ชนเพดาน ADC; ตรวจวงจร/การกดค้างและเพิ่มค่าตัวต้านทานหรือปรับวงจร
- **กดแล้วค่าลด:** ตั้ง `kPressIncreasesAdc = false`
- **COM ถูกใช้งาน:** ปิด Arduino Serial Monitor และโปรแกรมอื่นที่เปิดพอร์ต
- **หน้าเว็บไม่มีปุ่ม Serial:** ใช้ Chrome/Edge และเปิดผ่าน `tools\Start BoneGuard.cmd`
- **ต้องใช้ Wi‑Fi:** GPIO13 เป็น ADC2 บน ESP32 รุ่นคลาสสิกและชนกับ Wi‑Fi ควรย้าย SIG ไปขา ADC1 แล้วแก้ `kSignalPin`

## Validation

เวอร์ชันนี้ผ่านการทดสอบดังต่อไปนี้:

- Compile ด้วย ESP32 core 3.3.10
- Upload ไปยัง ESP32-D0WD-V3 ผ่าน CH9102 ที่ COM3 สำเร็จ
- รับ JSON ที่มี `values`, `raw` และ `baseline` ครบ 11 ช่อง
- หน้าเว็บโหลดผ่าน localhost โดยไม่มี console error และแสดง C0–C10 บนฝ่าเท้า

อ่าน [LLM_CONTEXT.md](LLM_CONTEXT.md) ก่อนให้ agent หรือ LLM อื่นแก้ไขระบบต่อ
