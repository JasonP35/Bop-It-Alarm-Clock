#define _DEFAULT_SOURCE
#include "hal/button.h"

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>
#include <errno.h>
#include <string.h>

// ---- Hardware settings ----
#define SPI_SPEED 1000000
#define SPI_BITS 8
#define SPI_MODE 0
#define PRESS_THRESHOLD 500    // ADC value meaning "pressed"

// MCP3208 channels for each button
static const uint8_t adcChannelMap[BUTTON_COUNT] = {
    7,  // black
    6,  // red
    5,  // green
    4   // blue
};

static int spi_fd = -1;
static bool buttonState[BUTTON_COUNT] = {false};
static int pressCount[BUTTON_COUNT] = {0};

// ----------------------------------------------------------
// SPI initialization
// ----------------------------------------------------------
int Button_init(const char *spiDevice)
{
    uint8_t mode = SPI_MODE;
    uint8_t bits = SPI_BITS;
    uint32_t speed = SPI_SPEED;

    spi_fd = open(spiDevice, O_RDWR);
    if (spi_fd < 0) {
        perror("Button HAL: Failed to open SPI device");
        return -1;
    }

    if (ioctl(spi_fd, SPI_IOC_WR_MODE, &mode) < 0 ||
        ioctl(spi_fd, SPI_IOC_WR_BITS_PER_WORD, &bits) < 0 ||
        ioctl(spi_fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed) < 0) 
    {
        perror("Button HAL: Failed to configure SPI");
        close(spi_fd);
        spi_fd = -1;
        return -1;
    }

    memset(buttonState, 0, sizeof(buttonState));
    memset(pressCount, 0, sizeof(pressCount));

    return 0;
}

void Button_shutdown(void)
{
    if (spi_fd >= 0)
        close(spi_fd);

    spi_fd = -1;
}

// ----------------------------------------------------------
// Read MCP3208 channel
// ----------------------------------------------------------
static int read_adc_channel(uint8_t channel)
{
    uint8_t tx[3];
    uint8_t rx[3];

    tx[0] = 0x06 | (channel >> 2);
    tx[1] = (channel & 0x03) << 6;
    tx[2] = 0x00;

    struct spi_ioc_transfer transfer = {
        .tx_buf = (unsigned long)tx,
        .rx_buf = (unsigned long)rx,
        .len = 3,
        .speed_hz = SPI_SPEED,
        .bits_per_word = SPI_BITS,
    };

    if (ioctl(spi_fd, SPI_IOC_MESSAGE(1), &transfer) < 0) {
        perror("Button HAL: SPI transfer failed");
        return -1;
    }

    return ((rx[1] & 0x0F) << 8) | rx[2];
}

// ----------------------------------------------------------
// Public API
// ----------------------------------------------------------
int Button_readRaw(ButtonId id)
{
    if (id >= BUTTON_COUNT)
        return -1;

    return read_adc_channel(adcChannelMap[id]);
}

bool Button_isPressed(ButtonId id)
{
    int val = Button_readRaw(id);
    if (val < 0) return false;

    return (val < PRESS_THRESHOLD);
}

// Detect rising edge and count presses
bool Button_pollEvent(ButtonId id, int *countOut)
{
    bool current = Button_isPressed(id);

    if (current != buttonState[id]) {
        buttonState[id] = current;

        if (current) {
            pressCount[id]++;
            if (countOut)
                *countOut = pressCount[id];
            return true;
        }
    }

    return false;
}
