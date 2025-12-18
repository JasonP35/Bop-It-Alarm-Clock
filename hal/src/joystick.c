#include "hal/joystick.h"
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>
#include <assert.h>

static bool initialized = false;
static int fd = -1;
static uint32_t speed = 250000;
static const char* dev = "/dev/spidev0.0";

// reads the ADC values from the MCP3208
static int read_ch(int ch) {
    uint8_t tx[3] = {
        (uint8_t)(0x06 | ((ch & 0x04) >> 2)),
        (uint8_t)((ch & 0x03) << 6),
        0x00
    };
    uint8_t rx[3] = {0};
    struct spi_ioc_transfer tr = {
        .tx_buf = (unsigned long)tx,
        .rx_buf = (unsigned long)rx,
        .len = 3,
        .speed_hz = speed,
        .bits_per_word = 8,
        .cs_change = 0
    };
    if (ioctl(fd, SPI_IOC_MESSAGE(1), &tr) < 1)
        return -1;
    return ((rx[1] & 0x0F) << 8) | rx[2]; // 12-bit result
}

// opens SPI device file to check that it is operable for other functions
bool joystick_init(void) {
    fd = open(dev, O_RDWR);
    if (fd < 0) {
        perror("open joystick SPI");
        return false;
    }
    initialized = true;
    return true;
}

JoystickDirection joystick_read(void) {
    assert(initialized);
    int ch0 = read_ch(0); // X-axis
    int ch1 = read_ch(1); // Y-axis
    if (ch0 < 0 || ch1 < 0) // ensures the readings are working, else do not use their data
        return JS_NONE;

    // thresholds based on personal testing of the joystick with a script
    const int LOW = 1000;
    const int HIGH = 3000;
    if (ch1 < LOW)  return JS_DOWN;
    if (ch1 > HIGH) return JS_UP;
    if (ch0 < LOW)  return JS_LEFT;
    if (ch0 > HIGH) return JS_RIGHT;
    return JS_NONE;
}

// cleans resources by closing the SPI device
void joystick_cleanup(void) {
    if (!initialized) return;
    close(fd);
    initialized = false;
}