// ===================================================================================
// Software I2C Master Functions for ATmega48/88/168/328(P)                  * v1.2 *
// ===================================================================================
//
// Simple I2C bitbanging. ACK bit of the slave is ignored. Clock stretching by the 
// slave is not allowed. External pull-up resistors (4k7 - 10k) are mandatory!
//
// Functions available:
// --------------------
// I2C_init()               I2C init function
// I2C_start(addr)          I2C start transmission, address must contain R/W bit
// I2C_restart(addr)        I2C restart transmission, address must contain R/W bit
// I2C_stop()               I2C stop transmission
// I2C_write(data)          I2C transmit one data byte to the slave
// I2C_read(ack)            I2C receive one data byte (set ack=0 for last byte)
//
// I2C_sendBuffer(addr,buf,len) Send buffer (*buf) with length (len) to device (addr)
// I2C_getBuffer(addr,buf,len)  Receive buffer (*buf) with length (len) from (addr)
// I2C_writeBuffer(buf,len)     Write buffer (*buf) with length (len) via I2C and stop
// I2C_readBuffer(buf,len)      Read buffer (*buf) with length (len) via I2C and stop
//
// Define SDA/SCL pin and clock rate below or in config.h!
//
// Further information:     https://github.com/wagiminator/ATtiny13-TinyOLEDdemo
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "system.h"
#include "gpio.h"

// I2C parameters (can be overwritten in config.h)
#include "../config.h"
#ifndef PIN_SDA
  #define PIN_SDA     PC4         // pin connected to serial data of the I2C bus
#endif
#ifndef PIN_SCL
  #define PIN_SCL     PC5         // pin connected to serial clock of the I2C bus
#endif
#ifndef I2C_CLKRATE
  #define I2C_CLKRATE 400000      // I2C bus clock rate in Hz
#endif

// I2C Functions
void I2C_init(void);              // I2C init function
void I2C_start(uint8_t addr);     // I2C start transmission
void I2C_restart(uint8_t addr);   // I2C restart transmission
void I2C_stop(void);              // I2C stop transmission
void I2C_write(uint8_t data);     // I2C transmit one data byte to the slave
uint8_t I2C_read(uint8_t ack);    // I2C receive one data byte from the slave

void I2C_writeBuffer(uint8_t* buf, uint16_t len);
void I2C_readBuffer(uint8_t* buf, uint16_t len);

#define I2C_sendBuffer(addr,buf,len)  do {I2C_start(addr); I2C_writeBuffer(buf,len);} while(0)
#define I2C_getBuffer(addr,buf,len)   do {I2C_start(addr); I2C_readBuffer(buf,len);} while(0)

#ifdef __cplusplus
}
#endif
