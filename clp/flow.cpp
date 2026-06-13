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

bool lerRegistrador(uint16_t reg, uint16_t &valor)
{
    uint8_t frame[8];

    frame[0] = 0x01; // Slave ID
    frame[1] = 0x03; // Read Holding Register
    frame[2] = reg >> 8;
    frame[3] = reg & 0xFF;
    frame[4] = 0x00;
    frame[5] = 0x01;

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

    while ((millis() - t0) < 500)
    {
        while (Serial485.available())
        {
            uint8_t b = Serial485.read();

            // Ignora byte 00 que aparece na sua placa
            if (idx == 0 && b == 0x00)
                continue;

            resposta[idx++] = b;
        }

        if (idx >= 7)
            break;
    }

    if (idx < 7)
        return false;

    if (resposta[0] != 0x01)
        return false;

    if (resposta[1] != 0x03)
        return false;

    valor = ((uint16_t)resposta[3] << 8) | resposta[4];

    return true;
}


float getInstantFlow()
{
    uint16_t regA;
    uint16_t regB;

    if (!lerRegistrador(0x003A, regA))
        return -1;

    if (!lerRegistrador(0x003B, regB))
        return -1;

    uint32_t raw = ((uint32_t)regA << 16) | regB;

    float air_flow = raw / 10.0;
    float air_flow_m3 = air_flow * 0.06;

    return air_flow_m3;
}

float getAccumulatedFlow()
{
    uint16_t regC;
    uint16_t regD;
    uint16_t regE;

    if (!lerRegistrador(0x003C, regC))
        return -1;

    if (!lerRegistrador(0x003D, regD))
        return -1;

    if (!lerRegistrador(0x003E, regE))
        return -1;

    float acumulado =
        ((float)regC * 65536.0) +
        ((float)regD * 100.0) +
        ((float)regE / 10.0);

    return acumulado;
}

// void setup()
// {
//     Serial.begin(115200);

//     pinMode(TXEN, OUTPUT);
//     digitalWrite(TXEN, LOW);

//     Serial485.begin(9600, SERIAL_8N1, RX485, TX485);

//     Serial.println("MF5200 iniciado");
// }

// void loop()
// {
//     float fluxo = getInstantFlow();
//     float acumulado = getAccumulatedFlow();

//     Serial.println("------------------------");

//     Serial.print("Fluxo Instantaneo: ");
//     Serial.print(fluxo/100);
//     Serial.println(" m3/h");

//     Serial.print("Fluxo Acumulado: ");
//     Serial.print(acumulado/100);
//     Serial.println(" m3");

//     delay(3000);
// }