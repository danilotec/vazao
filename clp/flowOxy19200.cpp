#include <Arduino.h>
#include <HardwareSerial.h>

#define TXEN  23
#define RX485 32
#define TX485 33

HardwareSerial Serial485(1);

#define ID_MF5200  1
#define ID_SENZTX  240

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

bool enviaFrame(uint8_t *frame, uint8_t tamanho)
{
    while (Serial485.available())
        Serial485.read();

    digitalWrite(TXEN, HIGH);
    delay(1);

    Serial485.write(frame, tamanho);
    Serial485.flush();

    digitalWrite(TXEN, LOW);

    return true;
}

bool lerHoldingRegister(uint8_t slaveId,
                        uint16_t reg,
                        uint16_t &valor)
{
    uint8_t frame[8];

    frame[0] = slaveId;
    frame[1] = 0x03;
    frame[2] = reg >> 8;
    frame[3] = reg & 0xFF;
    frame[4] = 0x00;
    frame[5] = 0x01;

    uint16_t crc = ModRTU_CRC(frame, 6);

    frame[6] = crc & 0xFF;
    frame[7] = crc >> 8;

    enviaFrame(frame, 8);

    uint8_t resposta[20];
    uint8_t idx = 0;

    unsigned long t0 = millis();

    while ((millis() - t0) < 500)
    {
        while (Serial485.available())
        {
            uint8_t b = Serial485.read();

            // Ignora byte espúrio da QSP
            if (idx == 0 && b == 0x00)
                continue;

            resposta[idx++] = b;
        }

        if (idx >= 7)
            break;
    }

    if (idx < 7)
        return false;

    if (resposta[0] != slaveId)
        return false;

    if (resposta[1] != 0x03)
        return false;

    valor = ((uint16_t)resposta[3] << 8) | resposta[4];

    return true;
}

bool lerFloatModbus(uint8_t slaveId,
                    uint16_t regInicial,
                    float &valor)
{
    uint8_t frame[8];

    frame[0] = slaveId;
    frame[1] = 0x03;
    frame[2] = regInicial >> 8;
    frame[3] = regInicial & 0xFF;
    frame[4] = 0x00;
    frame[5] = 0x02;

    uint16_t crc = ModRTU_CRC(frame, 6);

    frame[6] = crc & 0xFF;
    frame[7] = crc >> 8;

    enviaFrame(frame, 8);

    uint8_t resposta[20];
    uint8_t idx = 0;

    unsigned long t0 = millis();

    while ((millis() - t0) < 1000)
    {
        while (Serial485.available())
        {
            uint8_t b = Serial485.read();

            if (idx == 0 && b == 0x00)
                continue;

            resposta[idx++] = b;
        }

        if (idx >= 9)
            break;
    }

    if (idx < 9)
        return false;

    uint32_t raw =
        ((uint32_t)resposta[3] << 24) |
        ((uint32_t)resposta[4] << 16) |
        ((uint32_t)resposta[5] << 8)  |
        ((uint32_t)resposta[6]);

    memcpy(&valor, &raw, sizeof(float));

    return true;
}

/*********************************************************/
/* MF5200 */
/*********************************************************/

float getInstantFlow()
{
    uint16_t regA;
    uint16_t regB;

    if (!lerHoldingRegister(ID_MF5200, 0x003A, regA))
        return -1;

    if (!lerHoldingRegister(ID_MF5200, 0x003B, regB))
        return -1;

    uint32_t raw =
        ((uint32_t)regA << 16) |
        regB;

    float air_flow = raw / 10.0;
    float air_flow_m3 = air_flow * 0.06;

    return air_flow_m3;
}

float getAccumulatedFlow()
{
    uint16_t regC;
    uint16_t regD;
    uint16_t regE;

    if (!lerHoldingRegister(ID_MF5200, 0x003C, regC))
        return -1;

    if (!lerHoldingRegister(ID_MF5200, 0x003D, regD))
        return -1;

    if (!lerHoldingRegister(ID_MF5200, 0x003E, regE))
        return -1;

    return
        ((float)regC * 65536.0) +
        ((float)regD * 100.0) +
        ((float)regE / 10.0);
}

/*********************************************************/
/* SENZTX */
/*********************************************************/

bool performLiveReading()
{
    uint8_t frame[8];

    frame[0] = ID_SENZTX;
    frame[1] = 0x05;
    frame[2] = 0x00;
    frame[3] = 0x0C;
    frame[4] = 0xFF;
    frame[5] = 0x00;

    uint16_t crc = ModRTU_CRC(frame, 6);

    frame[6] = crc & 0xFF;
    frame[7] = crc >> 8;

    enviaFrame(frame, 8);

    delay(100);

    return true;
}

float getPureza()
{
    performLiveReading();

    float pureza;

    if (lerFloatModbus(ID_SENZTX, 0x0000, pureza))
        return pureza;

    return -1;
}

/*********************************************************/
/* SETUP */
/*********************************************************/

void setup()
{
    Serial.begin(115200);

    pinMode(TXEN, OUTPUT);
    digitalWrite(TXEN, LOW);

    Serial485.begin(
        19200,
        SERIAL_8N1,
        RX485,
        TX485);

    Serial.println("MF5200 + SENZTX");
}

/*********************************************************/
/* LOOP */
/*********************************************************/

void loop()
{
    float fluxo      = getInstantFlow();
    float acumulado  = getAccumulatedFlow();
    float pureza     = getPureza();

    Serial.println();
    Serial.println("================================");

    Serial.print("Fluxo Instantaneo: ");
    Serial.print(fluxo/100);
    Serial.println(" m3/h");

    Serial.print("Fluxo Acumulado: ");
    Serial.print(acumulado/100);
    Serial.println(" m3");

    Serial.print("Pureza O2: ");
    Serial.print(pureza);
    Serial.println(" %");

    Serial.println("================================");

    delay(2000);
}