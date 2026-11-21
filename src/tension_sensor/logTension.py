import serial

PORT = "/dev/cu.usbserial-110"   # change this to your port
BAUD = 115200                     # must match Serial.begin() on the ESP32
OUT = "tension_log.csv"

with serial.Serial(PORT, BAUD, timeout=1) as ser, open(OUT, "w") as f:
    print("Logging... press Ctrl+C to stop")
    try:
        while True:
            line = ser.readline().decode("utf-8", errors="ignore").strip()
            # keep the header and data lines; skip boot messages and junk
            if line.startswith("time_ms") or line[:1].isdigit():
                f.write(line + "\n")
                f.flush()
    except KeyboardInterrupt:
        print("Stopped. Saved to", OUT)