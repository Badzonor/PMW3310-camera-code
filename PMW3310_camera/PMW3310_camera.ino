#include <SPI.h>

#define CS_PIN 21

#define T_LOAD          10  // us
#define T_SRAD          160 // us
#define T_SCLK_NCS_WR   35  // us
#define T_SWR           180 // us

uint8_t frame[900];
uint64_t target;

void setup() {
  delay(100);
  Serial.begin(1000000);

  // Connector pinout: GND CS CLK MOSI MISO
  SPI.begin(16, 17, 18, CS_PIN);
  pinMode(CS_PIN, OUTPUT);
  digitalWrite(CS_PIN, HIGH);
  
  delay(10);
  write_reg(0x3A, 0x5A); // Powerup command
  delay(100);
  target=micros()+16666;
}

void loop() {
 write_reg(0x12, 0x83);
 write_reg(0x12, 0xC5);

 Serial.write(frame, 900);

 while(target >= micros())
   delayMicroseconds(50);

 SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE3));
 digitalWrite(CS_PIN, LOW);
 SPI.transfer(0x64);
 delayMicroseconds(T_SRAD);
 for(uint16_t i=0; i<900; i++) 
 {
  frame[i]=SPI.transfer(0xFF);
  delayMicroseconds(4);
 }
 digitalWrite(CS_PIN, HIGH);
 SPI.endTransaction();
 delayMicroseconds(180);

 target+=16666;
}

void write_reg(uint8_t addr, uint8_t data) {
  SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE3));
  digitalWrite(CS_PIN, LOW);
  SPI.transfer(addr|0x80);
  SPI.transfer(data);
  delayMicroseconds(T_SCLK_NCS_WR);
  digitalWrite(CS_PIN, HIGH);
  SPI.endTransaction();
  delayMicroseconds(T_SWR);
}

uint8_t read_reg(uint8_t addr) {
  SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE3));
  digitalWrite(CS_PIN, LOW);
  SPI.transfer(addr&0x7F);
  delayMicroseconds(T_SRAD);
  uint8_t data = SPI.transfer(0xFF);
  digitalWrite(CS_PIN, HIGH);
  SPI.endTransaction();
  delayMicroseconds(T_SWR);
  return(data);
}
