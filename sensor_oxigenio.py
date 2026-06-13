#type: ignore
import minimalmodbus
import serial
import time

ID = 240

inst = minimalmodbus.Instrument("COM5", ID)

inst.serial.baudrate = 19200
inst.serial.bytesize = 8
inst.serial.parity = serial.PARITY_NONE
inst.serial.stopbits = 1
inst.serial.timeout = 1

inst.mode = minimalmodbus.MODE_RTU
inst.debug = True

while True:

    try:

        # Coil 12 = Perform Live Reading
        inst.write_bit(
            registeraddress=12,
            value=1,
            functioncode=5
        )

        time.sleep(0.1)

        pureza = inst.read_float(
            registeraddress=0,
            functioncode=3,
            byteorder=minimalmodbus.BYTEORDER_BIG
        )

        print(f"Pureza = {pureza:.2f}%")

    except Exception as e:

        print("Erro:", e)

    time.sleep(2)