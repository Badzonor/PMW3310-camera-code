#include <SPI.h>

#define CS_PIN 21

#define CAMERA 0
#define POSITION 1

#define T_LOAD          10  // us
#define T_SRAD          160 // us
#define T_SCLK_NCS_WR   35  // us
#define T_SWR           180 // us

uint8_t frame[900];
uint64_t target;
int64_t posx = 0, posy = 0;

bool system_mode = POSITION;
uint8_t data_set = 0;

uint8_t update_cnt = 0;
double cal = 3230;     // [px/m]
double pos[2], spd[2], acl[2];  // [m] [km/h] [m/s2]


/*
  COMMAD LIST
  C. Switch to camera mode
  P. Switch to position mode
  S. Set calibration value (for speed measurment)

  DATA MODE
  0. pos
  1. spd
  2. acl
  3. spd acl
  4. pos spd acl
  5. raw x
  6. raw y
  7. raw
*/

void setup() {
  delay(100);
  Serial.begin(1000000);

  // Connector pinout: GND CS CLK MOSI MISO
  SPI.begin(16, 17, 18, CS_PIN);
  pinMode(CS_PIN, OUTPUT);
  digitalWrite(CS_PIN, HIGH);

  mouse_init();
  target = micros() + 16666;
}

void loop() {
  // Changing modes
  if (Serial.available())
  {
    uint8_t cmd = Serial.read();
    if ((cmd == 'C') || (cmd == 'c'))
    {
      system_mode = CAMERA;
      Serial.println("");
      Serial.println("Changing to camera mode");
      mouse_init();
      delay(1000);
      target = micros() + 16666;
    }
    else if ((cmd == 'P') || (cmd == 'p'))
    {
      system_mode = POSITION;
      Serial.println("");
      Serial.println("Changing to position mode");
      mouse_init();
      delay(1000);
    }
    else if ((cmd == 'S') || (cmd == 's')) // Format S3600, S0009, S9999 etc
    {
      cal = 0;
      for (uint8_t i = 0; i < 4; i++) cal = (cal * 10) + (Serial.read() - 48);
      Serial.println("");
      Serial.print("Set calibration value to ");
      Serial.println(cal);
    }
    else if ((cmd >= '0') && (cmd <= '7'))
    {
      Serial.println("");
      Serial.println("Changing position data set");
      data_set = (cmd - 48);
    }
  }

  // Position mode
  if (system_mode == POSITION)
  {
    while (target >= micros())
      delayMicroseconds(50);

    SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE3));
    digitalWrite(CS_PIN, LOW);
    SPI.transfer(0x50);
    delayMicroseconds(T_SRAD);
    uint8_t motion[12];
    for (uint8_t i = 0; i < 12; i++)
      motion[i] = SPI.transfer(0xFF);

    digitalWrite(CS_PIN, HIGH);
    SPI.endTransaction();

    posx -= int16_t((motion[3] << 8) + motion[2]);
    posy -= int16_t((motion[5] << 8) + motion[4]);

    // Calculate accual values from raw data

    pos[0] = posy / cal;

    if ((update_cnt & 1) == 1) // Update speed on that cycle
    {
      spd[0] = (pos[0] - pos[1]) * 20 * 3.6;
      pos[1] = pos[0];
    }
    if ((update_cnt & 3) == 3) // Update accel on that cycle
    {
      acl[0] = ((spd[0] - spd[1]) / 3.6) * 10;
      spd[1] = spd[0];
    }
    update_cnt++;



    if ((data_set == 0) || (data_set == 4))
    {
      Serial.print(pos[0], 3);
      Serial.print(" m   ");
    }
    if ((data_set == 1) || (data_set == 3) || (data_set == 4))
    {
      Serial.print(spd[0], 2);
      Serial.print(" km/h   ");
    }
    if ((data_set == 2) || (data_set == 3) || (data_set == 4))
    {
      Serial.print(acl[0], 2);
      Serial.print(" m/s2   ");
    }
    if ((data_set == 5) || (data_set == 7))
    {
      Serial.print(posx);
      Serial.print(" px   ");
    }
    if ((data_set == 6) || (data_set == 7))
    {
      Serial.print(posy);
      Serial.print(" px   ");
    }

    Serial.println("");

    target += 25000;
  }

  // Camera mode
  if (system_mode == CAMERA)
  {
    write_reg(0x12, 0x83);
    write_reg(0x12, 0xC5);

    Serial.write(frame, 900);

    while (target >= micros())
      delayMicroseconds(50);

    SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE3));
    digitalWrite(CS_PIN, LOW);
    SPI.transfer(0x64);
    delayMicroseconds(T_SRAD);
    for (uint16_t i = 0; i < 900; i++)
    {
      frame[i] = SPI.transfer(0xFF);
      delayMicroseconds(4);
    }
    digitalWrite(CS_PIN, HIGH);
    SPI.endTransaction();
    delayMicroseconds(180);

    target += 16666;
  }
}

void mouse_init()
{
  delay(10);
  write_reg(0x3A, 0x5A); // Powerup command
  delay(100);
  write_reg(0x10, 0x00); // Rest mode disable

  write_reg(0x0F, 0x63); // CPI 5000
  write_reg(0x50, 0x00); // Write to motion_burst
}

void write_reg(uint8_t addr, uint8_t data) {
  SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE3));
  digitalWrite(CS_PIN, LOW);
  SPI.transfer(addr | 0x80);
  SPI.transfer(data);
  delayMicroseconds(T_SCLK_NCS_WR);
  digitalWrite(CS_PIN, HIGH);
  SPI.endTransaction();
  delayMicroseconds(T_SWR);
}

uint8_t read_reg(uint8_t addr) {
  SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE3));
  digitalWrite(CS_PIN, LOW);
  SPI.transfer(addr & 0x7F);
  delayMicroseconds(T_SRAD);
  uint8_t data = SPI.transfer(0xFF);
  digitalWrite(CS_PIN, HIGH);
  SPI.endTransaction();
  delayMicroseconds(T_SWR);
  return (data);
}
