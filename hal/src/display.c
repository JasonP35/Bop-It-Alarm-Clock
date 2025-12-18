/* hal/src/display.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>
#include <gpiod.h>
#include <errno.h>

#include "hal/display.h"

/* ---------- CONFIG ---------- */
#define SPI_DEV      "/dev/spidev0.0"
#define GPIO_CHIP    "/dev/gpiochip2"
#define DC_NAME      "GPIO15"
#define RST_NAME     "GPIO14"

// LOWERED SPEED: 4MHz is more stable and prevents "static" pixels
#define SPI_SPEED    4000000 

#define TFT_WIDTH    128
#define TFT_HEIGHT   160

/* ST7735S commands */
#define ST77_SWRESET 0x01
#define ST77_SLPOUT  0x11
#define ST77_INVON   0x21
#define ST77_DISPON  0x29
#define ST77_CASET   0x2A
#define ST77_RASET   0x2B
#define ST77_RAMWR   0x2C
#define ST77_MADCTL  0x36
#define ST77_COLMOD  0x3A
#define ST77_NORON   0x13

/* Globals */
static int spi_fd = -1;
static struct gpiod_chip *chip = NULL;
static struct gpiod_line_request *lcd_req = NULL;
static unsigned DC_OFF = 0, RST_OFF = 0;

/* --- STATE CACHING --- */
static int last_h = -1;
static int last_m = -1;
static int last_s = -1; 

static int last_ah = -1;
static int last_am = -1;
static int last_a_en = -1;
static int last_a_edit = -1;

static int last_t_min = -1;
static int last_t_sec = -1;
static int last_t_run = -1;
static int last_t_edit = -1;

/* --- OFFSETS --- */
// Set to 0. The Init function wipes the full 132x162 RAM, so we don't need to hide edges.
static int16_t X_OFF = 0; 
static int16_t Y_OFF = 0; 

/* --- FONT DATA --- */
static const uint8_t font[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5F, 0x00, 0x00, 0x00, 0x07, 0x00, 0x07, 0x00, 0x14, 0x7F, 0x14, 0x7F, 0x14,
    0x24, 0x2A, 0x7F, 0x2A, 0x12, 0x23, 0x13, 0x08, 0x64, 0x62, 0x36, 0x49, 0x55, 0x22, 0x50, 0x00, 0x05, 0x03, 0x00, 0x00,
    0x00, 0x1C, 0x22, 0x41, 0x00, 0x00, 0x41, 0x22, 0x1C, 0x00, 0x08, 0x2A, 0x1C, 0x2A, 0x08, 0x08, 0x08, 0x3E, 0x08, 0x08,
    0x00, 0x50, 0x30, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08, 0x08, 0x00, 0x60, 0x60, 0x00, 0x00, 0x20, 0x10, 0x08, 0x04, 0x02,
    0x3E, 0x51, 0x49, 0x45, 0x3E, 0x00, 0x42, 0x7F, 0x40, 0x00, 0x42, 0x61, 0x51, 0x49, 0x46, 0x21, 0x41, 0x45, 0x4B, 0x31,
    0x18, 0x14, 0x12, 0x7F, 0x10, 0x27, 0x45, 0x45, 0x45, 0x39, 0x3C, 0x4A, 0x49, 0x49, 0x30, 0x01, 0x71, 0x09, 0x05, 0x03,
    0x36, 0x49, 0x49, 0x49, 0x36, 0x06, 0x49, 0x49, 0x29, 0x1E, 0x00, 0x36, 0x36, 0x00, 0x00, 0x00, 0x56, 0x36, 0x00, 0x00,
    0x00, 0x08, 0x14, 0x22, 0x41, 0x14, 0x14, 0x14, 0x14, 0x14, 0x41, 0x22, 0x14, 0x08, 0x00, 0x02, 0x01, 0x51, 0x09, 0x06,
    0x32, 0x49, 0x79, 0x41, 0x3E, 0x7E, 0x11, 0x11, 0x11, 0x7E, 0x7F, 0x49, 0x49, 0x49, 0x36, 0x3E, 0x41, 0x41, 0x41, 0x22,
    0x7F, 0x41, 0x41, 0x22, 0x1C, 0x7F, 0x49, 0x49, 0x49, 0x41, 0x7F, 0x09, 0x09, 0x01, 0x01, 0x3E, 0x41, 0x41, 0x51, 0x32,
    0x7F, 0x08, 0x08, 0x08, 0x7F, 0x00, 0x41, 0x7F, 0x41, 0x00, 0x20, 0x40, 0x41, 0x3F, 0x01, 0x7F, 0x08, 0x14, 0x22, 0x41,
    0x7F, 0x40, 0x40, 0x40, 0x40, 0x7F, 0x02, 0x04, 0x02, 0x7F, 0x7F, 0x04, 0x08, 0x10, 0x7F, 0x3E, 0x41, 0x41, 0x41, 0x3E,
    0x7F, 0x09, 0x09, 0x09, 0x06, 0x3E, 0x41, 0x51, 0x21, 0x5E, 0x7F, 0x09, 0x19, 0x29, 0x46, 0x46, 0x49, 0x49, 0x49, 0x31,
    0x01, 0x01, 0x7F, 0x01, 0x01, 0x3F, 0x40, 0x40, 0x40, 0x3F, 0x1F, 0x20, 0x40, 0x20, 0x1F, 0x3F, 0x40, 0x38, 0x40, 0x3F,
    0x63, 0x14, 0x08, 0x14, 0x63, 0x03, 0x04, 0x78, 0x04, 0x03, 0x61, 0x51, 0x49, 0x45, 0x43, 0x00, 0x7F, 0x41, 0x41, 0x00,
    0x02, 0x04, 0x08, 0x10, 0x20, 0x00, 0x41, 0x41, 0x7F, 0x00, 0x04, 0x02, 0x01, 0x02, 0x04, 0x40, 0x40, 0x40, 0x40, 0x40
};

/* --- DRIVER HELPERS --- */
static void msleep(unsigned ms){
    struct timespec ts = { ms/1000, (long)(ms%1000)*1000000L };
    nanosleep(&ts, NULL);
}

static int spi_write(const uint8_t *buf, size_t len){
    struct spi_ioc_transfer tr = {
        .tx_buf = (unsigned long)buf, .len = len,
        .speed_hz = SPI_SPEED, .bits_per_word = 8
    };
    return ioctl(spi_fd, SPI_IOC_MESSAGE(1), &tr);
}

static void dc_cmd(void){ gpiod_line_request_set_value(lcd_req, DC_OFF, 0); }
static void dc_data(void){ gpiod_line_request_set_value(lcd_req, DC_OFF, 1); }
static void write_cmd(uint8_t cmd){ dc_cmd(); spi_write(&cmd, 1); }
static void write_data(const uint8_t *data, size_t len){ dc_data(); spi_write(data, len); }
static void write_data8(uint8_t v){ write_data(&v, 1); }

/* --- ADDRESS WINDOW SETUP --- */
static void set_window_raw(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1){
    uint8_t ca[4]={x0>>8,x0,x1>>8,x1};
    uint8_t ra[4]={y0>>8,y0,y1>>8,y1};
    write_cmd(ST77_CASET); write_data(ca,4);
    write_cmd(ST77_RASET); write_data(ra,4);
    write_cmd(ST77_RAMWR);
}

static void set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1){
    x0+=X_OFF; x1+=X_OFF; y0+=Y_OFF; y1+=Y_OFF;
    set_window_raw(x0, y0, x1, y1);
}

/* --- FILL RECT FUNCTIONS --- */
static void fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color){
    // Bounds Clamping
    if(x >= TFT_WIDTH || y >= TFT_HEIGHT) return;
    if(x + w > TFT_WIDTH) w = TFT_WIDTH - x;
    if(y + h > TFT_HEIGHT) h = TFT_HEIGHT - y;
    if(!w || !h) return;

    set_window(x, y, x+w-1, y+h-1);
    
    size_t count = w*h;
    uint8_t high = color >> 8, low = color & 0xFF;
    uint8_t buf[1024];
    for(int i=0; i<512; i++){ buf[2*i]=high; buf[2*i+1]=low; }
    
    dc_data();
    while(count > 0){
        size_t n = (count > 512) ? 512 : count;
        spi_write(buf, n*2);
        count -= n;
    }
}

static void fill_rect_raw(uint16_t w, uint16_t h, uint16_t color){
    set_window_raw(0, 0, w-1, h-1);
    size_t count = (size_t)w*h;
    uint8_t high = color >> 8, low = color & 0xFF;
    uint8_t buf[1024];
    for(int i=0; i<512; i++){ buf[2*i]=high; buf[2*i+1]=low; }
    dc_data();
    while(count > 0){
        size_t n = (count > 512) ? 512 : count;
        spi_write(buf, n*2);
        count -= n;
    }
}

/* --- PUBLIC INIT --- */
int Display_init(void){
    spi_fd = open(SPI_DEV, O_RDWR);
    if(spi_fd < 0) { perror("Display: Failed to open SPI"); return -1; }

    chip = gpiod_chip_open(GPIO_CHIP);
    if(!chip) { perror("Display: Failed to open GPIO Chip"); close(spi_fd); return -1; }

    int dc_res = gpiod_chip_get_line_offset_from_name(chip, DC_NAME);
    int rst_res = gpiod_chip_get_line_offset_from_name(chip, RST_NAME);

    if (dc_res < 0 || rst_res < 0) {
        gpiod_chip_close(chip); close(spi_fd); return -1;
    }

    DC_OFF = (unsigned)dc_res;
    RST_OFF = (unsigned)rst_res;

    struct gpiod_line_settings *ls = gpiod_line_settings_new();
    gpiod_line_settings_set_direction(ls, GPIOD_LINE_DIRECTION_OUTPUT);
    struct gpiod_line_config *lc = gpiod_line_config_new();
    unsigned lines[] = {DC_OFF, RST_OFF};
    gpiod_line_config_add_line_settings(lc, lines, 2, ls);
    
    struct gpiod_request_config *rc = gpiod_request_config_new();
    gpiod_request_config_set_consumer(rc, "display_lib");
    lcd_req = gpiod_chip_request_lines(chip, rc, lc);

    gpiod_line_settings_free(ls);
    gpiod_line_config_free(lc);
    gpiod_request_config_free(rc);

    if (!lcd_req) {
        gpiod_chip_close(chip); close(spi_fd); return -1;
    }

    gpiod_line_request_set_value(lcd_req, RST_OFF, 0); msleep(20);
    gpiod_line_request_set_value(lcd_req, RST_OFF, 1); msleep(120);
    
    write_cmd(ST77_SWRESET); msleep(150);
    write_cmd(ST77_SLPOUT);  msleep(255);
    write_cmd(ST77_COLMOD);  write_data8(0x05);
    write_cmd(ST77_MADCTL);  write_data8(0xC0 | 0x08);
    write_cmd(ST77_INVON);
    write_cmd(ST77_DISPON);
    
    // Wipe extended memory to clear noise
    fill_rect_raw(132, 162, COLOR_WHITE);
    return 0;
}

void Display_cleanup(void){
    if(lcd_req) { gpiod_line_request_release(lcd_req); lcd_req = NULL; }
    if(chip) { gpiod_chip_close(chip); chip = NULL; }
    if(spi_fd >= 0) { close(spi_fd); spi_fd = -1; }
}

void Display_clear(uint16_t color){
    // Invalidate ALL cache
    last_h = -1; last_m = -1; last_s = -1;
    last_ah = -1; last_am = -1; last_a_en = -1; last_a_edit = -1;
    last_t_min = -1; last_t_sec = -1; last_t_run = -1; last_t_edit = -1;
    fill_rect(0, 0, TFT_WIDTH, TFT_HEIGHT, color);
}

/* --- TEXT RENDERING --- */
static void draw_char(int x, int y, char c, uint16_t color, uint16_t bg, int size){
    if(c < 32 || c > 95) return; 
    const uint8_t *glyph = &font[(c - 32) * 5];
    for(int i=0; i<5; i++){ 
        uint8_t line = glyph[i];
        for(int j=0; j<8; j++){ 
            if(line & 0x01){
                if(size == 1) fill_rect(x+i, y+j, 1, 1, color);
                else fill_rect(x+(i*size), y+(j*size), size, size, color);
            } else if(bg != color) {
                if(size == 1) fill_rect(x+i, y+j, 1, 1, bg);
                else fill_rect(x+(i*size), y+(j*size), size, size, bg);
            }
            line >>= 1;
        }
    }
}

void Display_drawString(int x, int y, const char *text, uint16_t color, uint16_t bg, int size){
    while(*text){
        draw_char(x, y, *text, color, bg, size);
        x += 6 * size; 
        if(x + 5*size >= TFT_WIDTH) break;
        text++;
    }
}

void Display_showGameMessage(const char *message, uint16_t color){
    int y_start = 80;
    fill_rect(0, y_start, TFT_WIDTH, TFT_HEIGHT-y_start, COLOR_WHITE);
    int size = 2;
    int len = strlen(message);
    int text_width = len * 6 * size;
    int x = (TFT_WIDTH - text_width) / 2;
    if (x < 0) x = 0;
    Display_drawString(x, y_start + 10, message, color, COLOR_WHITE, size);
}

/* --- CLOCK DRAWING --- */
typedef struct { uint8_t segs[7]; } SegMap;
static const SegMap DIGITS[] = {
    {{1,1,1,1,1,1,0}}, {{0,1,1,0,0,0,0}}, {{1,1,0,1,1,0,1}}, {{1,1,1,1,0,0,1}}, {{0,1,1,0,0,1,1}},
    {{1,0,1,1,0,1,1}}, {{1,0,1,1,1,1,1}}, {{1,1,1,0,0,0,0}}, {{1,1,1,1,1,1,1}}, {{1,1,1,1,0,1,1}}
};

static void draw_digit_7seg(int x, int y, int val, uint16_t color, uint16_t bg){
    int s = 1; 
    int w = 22, h = 40, thick = 4;
    fill_rect(x, y, w, h, bg); 
    if(val < 0 || val > 9) return;
    const uint8_t *d = DIGITS[val].segs;
    if(d[0]) fill_rect(x+s, y, w-2*s, thick, color);       
    if(d[1]) fill_rect(x+w-thick, y+s, thick, h/2-s, color); 
    if(d[2]) fill_rect(x+w-thick, y+h/2, thick, h/2-s, color); 
    if(d[3]) fill_rect(x+s, y+h-thick, w-2*s, thick, color); 
    if(d[4]) fill_rect(x, y+h/2, thick, h/2-s, color);     
    if(d[5]) fill_rect(x, y+s, thick, h/2-s, color);       
    if(d[6]) fill_rect(x+s, y+h/2-thick/2, w-2*s, thick, color); 
}

void Display_drawTime(int h, int m, int s){
    int x_start = 4;
    int y_pos = 20;
    int digit_w = 24;
    int minute_offset = 10;
    
    // --- Draw Hours ---
    if(h != last_h){
        draw_digit_7seg(x_start, y_pos, h/10, COLOR_BLACK, COLOR_WHITE);
        draw_digit_7seg(x_start+digit_w, y_pos, h%10, COLOR_BLACK, COLOR_WHITE);
        last_h = h;
    }
    
    // --- Draw Minutes ---
    if(m != last_m){
        draw_digit_7seg(x_start + digit_w*2 + minute_offset, y_pos, m/10, COLOR_BLACK, COLOR_WHITE);
        draw_digit_7seg(x_start + digit_w*3 + minute_offset, y_pos, m%10, COLOR_BLACK, COLOR_WHITE);
        last_m = m;
    }
    
    // --- Draw Colon (STATIC - NO BLINK) ---
    // Only draw if last_s is -1 (meaning the screen was just cleared/initialized)
    if (last_s == -1) {
        int colon_x = x_start + digit_w*2;
        
        // Draw the dots permanently in BLACK
        fill_rect(colon_x + 2, y_pos + 10, 6, 6, COLOR_BLACK);
        fill_rect(colon_x + 2, y_pos + 26, 6, 6, COLOR_BLACK);
    }
    
    // Update state so we know time is passing, but don't redraw the colon
    last_s = s;
}


void Display_drawTimer(int min, int sec, bool running, int editMode) {
    if (min == last_t_min && sec == last_t_sec && running == last_t_run && editMode == last_t_edit) return;
    
    int x_start = 4;
    int y_pos = 20;
    int digit_w = 24;

    if (last_t_edit == -1) { 
        fill_rect(0, 0, TFT_WIDTH, TFT_HEIGHT, COLOR_WHITE); 
        Display_drawString(10, 5, "TIMER MODE", COLOR_BLACK, COLOR_WHITE, 1);
        fill_rect(x_start + digit_w*2 + 2, y_pos + 10, 4, 4, COLOR_BLACK); 
        fill_rect(x_start + digit_w*2 + 2, y_pos + 26, 4, 4, COLOR_BLACK);
    }

    if (min != last_t_min || editMode != last_t_edit) {
        uint16_t mCol = (editMode == 1) ? COLOR_BLUE : COLOR_BLACK;
        draw_digit_7seg(x_start, y_pos, min/10, mCol, COLOR_WHITE);
        draw_digit_7seg(x_start+digit_w, y_pos, min%10, mCol, COLOR_WHITE);
    }

    if (sec != last_t_sec || editMode != last_t_edit) {
        uint16_t sCol = (editMode == 2) ? COLOR_BLUE : COLOR_BLACK;
        int minute_offset = 10;
        draw_digit_7seg(x_start + digit_w*2 + minute_offset, y_pos, sec/10, sCol, COLOR_WHITE);
        draw_digit_7seg(x_start + digit_w*3 + minute_offset, y_pos, sec%10, sCol, COLOR_WHITE);
    }

    if (running != last_t_run || editMode != last_t_edit) {
        fill_rect(0, 70, TFT_WIDTH, 90, COLOR_WHITE);
        char buf[20];
        if (running) {
            snprintf(buf, sizeof(buf), "STATUS: RUNNING ");
            Display_drawString(10, 70, buf, COLOR_GREEN, COLOR_WHITE, 1);
        } else {
            snprintf(buf, sizeof(buf), "STATUS: PAUSED  ");
            Display_drawString(10, 70, buf, COLOR_RED, COLOR_WHITE, 1);
        }

        if (editMode != 0) {
            Display_drawString(10, 90, "JOY: UP(+)/DOWN(-)", COLOR_BLACK, COLOR_WHITE, 1);
            Display_drawString(10, 100, "BLUE: DONE", COLOR_BLUE, COLOR_WHITE, 1);
        }
        else{
        Display_drawString(10, 90, "BLK: SET MIN", COLOR_BLACK, COLOR_WHITE, 1);
        Display_drawString(10, 100, "RED: SET SEC", COLOR_BLACK, COLOR_WHITE, 1);
        Display_drawString(10, 110, "GREEN: START TIME", COLOR_BLACK, COLOR_WHITE, 1);

        }
    }
    
    last_t_min = min; last_t_sec = sec; last_t_run = running; last_t_edit = editMode;
}

void Display_drawAlarmStatus(int ah, int am, bool enabled, int editMode){
    if (ah == last_ah && am == last_am && enabled == last_a_en && editMode == last_a_edit) return;

    fill_rect(0, 70, TFT_WIDTH, 90, COLOR_WHITE);

    if (!enabled && editMode == 0) {
        Display_drawString(10, 70, "ALARM: OFF      ", COLOR_BLACK, COLOR_WHITE, 1);
        Display_drawString(5, 90,  "BLK: SET HOUR", COLOR_BLACK, COLOR_WHITE, 1);
        Display_drawString(5, 100, "RED: SET MIN",  COLOR_BLACK, COLOR_WHITE, 1);
        Display_drawString(5, 110, "JOY >: TIMER",  COLOR_BLACK, COLOR_WHITE, 1);
    } 
    else {
        Display_drawString(10, 70, "ALARM: ", COLOR_BLACK, COLOR_WHITE, 1);
        
        char buf[5];
        snprintf(buf, sizeof(buf), "%02d", ah);
        uint16_t hColor = (editMode == 1) ? COLOR_BLUE : COLOR_RED;
        Display_drawString(10 + (7*6), 70, buf, hColor, COLOR_WHITE, 1);
        
        Display_drawString(10 + (9*6), 70, ":", COLOR_BLACK, COLOR_WHITE, 1);
        
        snprintf(buf, sizeof(buf), "%02d", am);
        uint16_t mColor = (editMode == 2) ? COLOR_BLUE : COLOR_RED;
        Display_drawString(10 + (10*6), 70, buf, mColor, COLOR_WHITE, 1);

        if (editMode != 0) {
            Display_drawString(10, 90, "JOY: UP(+)/DOWN(-)", COLOR_BLACK, COLOR_WHITE, 1);
            Display_drawString(10, 100, "BLUE: DONE", COLOR_BLUE, COLOR_WHITE, 1);
        } else {
            Display_drawString(10, 90,  "BLK: SET HOUR", COLOR_BLACK, COLOR_WHITE, 1);
            Display_drawString(10, 100, "RED: SET MIN",  COLOR_BLACK, COLOR_WHITE, 1);
            Display_drawString(10, 110, "GREEN: ALARM OFF",  COLOR_BLACK, COLOR_WHITE, 1);
            Display_drawString(10, 120, "JOY -> : TIMER",  COLOR_BLACK, COLOR_WHITE, 1);
        }
    }

    last_ah = ah; last_am = am; last_a_en = enabled; last_a_edit = editMode;
}