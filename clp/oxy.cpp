#include <Arduino.h>
#include <HardwareSerial.h>

#define TXEN  23
#define RX485 32
#define TX485 33

HardwareSerial Serial485(1);

uint16_t ModRTU_CRC(uint8_t *buf, int len)
{
    uint16_t crc = 0xFFFF;

    for (int pos = 0; pos < len; pos++)
    {
        crc ^= buf[pos];

        for (int i = 0; i < 8; i++)
        {
            if (crc & 1)
            {
                crc >>= 1;
                crc ^= 0xA001;
            }
            else
            {
                crc >>= 1;
            }
        }
    }

    return crc;
}

bool performLiveReading()
{
    uint8_t frame[8];

    frame[0] = 240;     // ID padrão do SenzTx
    frame[1] = 0x05;    // Write Single Coil

    frame[2] = 0x00;
    frame[3] = 0x0C;    // Coil 12

    frame[4] = 0xFF;
    frame[5] = 0x00;    // ON

    uint16_t crc = ModRTU_CRC(frame, 6);

    frame[6] = crc & 0xFF;
    frame[7] = crc >> 8;

    while (Serial485.available())
        Serial485.read();

    digitalWrite(TXEN, HIGH);
    delay(1);

    Serial485.write(frame, 8);
    Serial485.flush();

    digitalWrite(TXEN, LOW);

    delay(100);

    return true;
}

bool lerFloat(uint16_t regInicial, float &valor)
{
    uint8_t frame[8];

    frame[0] = 240;      // ID padrão
    frame[1] = 0x03;

    frame[2] = regInicial >> 8;
    frame[3] = regInicial & 0xFF;

    frame[4] = 0x00;
    frame[5] = 0x02;     // 2 registradores

    uint16_t crc = ModRTU_CRC(frame, 6);

    frame[6] = crc & 0xFF;
    frame[7] = crc >> 8;

    while (Serial485.available())
        Serial485.read();

    digitalWrite(TXEN, HIGH);
    delay(1);

    Serial485.write(frame, 8);
    Serial485.flush();

    digitalWrite(TXEN, LOW);

    uint8_t resposta[20];
    uint8_t idx = 0;

    unsigned long t0 = millis();

    while (millis() - t0 < 1000)
    {
        while (Serial485.available())
        {
            uint8_t b = Serial485.read();

            if(idx == 0 && b == 0x00)
                continue;

            resposta[idx++] = b;
        }

        if(idx >= 9)
            break;
    }

    if(idx < 9)
        return false;

    uint32_t raw =
        ((uint32_t)resposta[3] << 24) |
        ((uint32_t)resposta[4] << 16) |
        ((uint32_t)resposta[5] << 8)  |
        ((uint32_t)resposta[6]);

    memcpy(&valor, &raw, sizeof(float));

    return true;
}

float getPureza()
{
    performLiveReading();

    float pureza;

    if(lerFloat(0, pureza))
        Serial.println(pureza);
        return pureza;

    return -1;
}

void setup()
{
    Serial.begin(115200);

    pinMode(TXEN, OUTPUT);
    digitalWrite(TXEN, LOW);

    Serial485.begin(19200, SERIAL_8N1, RX485, TX485);

    Serial.println("SenzTx iniciado");
}

void loop()
{
    float pureza = getPureza();

    Serial.print("Pureza O2: ");
    Serial.print(pureza);
    Serial.println(" %");

    delay(2000);
}