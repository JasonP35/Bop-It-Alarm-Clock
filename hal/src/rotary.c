
#include "hal/rotary.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <gpiod.h>

#define GPIO_CHIP_DEV  "/dev/gpiochip2"
#define CLK_OFFSET     7
#define DT_OFFSET      8


static struct gpiod_chip         *s_chip = NULL;
static struct gpiod_line_request *s_req  = NULL;

static int s_lastClk = 0;

//failure handle
static void die(const char *msg) { perror(msg); exit(EXIT_FAILURE); }

static inline int read_line(unsigned int offset)
{
    int v = gpiod_line_request_get_value(s_req, offset);
    if (v < 0) die("gpiod_line_request_get_value");
    return v ? 1 : 0;
}

static inline int read_clk(void) { return read_line(CLK_OFFSET); }
static inline int read_dt (void) { return read_line(DT_OFFSET ); }

void Rotary_init(void)
{
    s_chip = gpiod_chip_open(GPIO_CHIP_DEV);
    if (!s_chip) die("gpiod_chip_open");

    struct gpiod_line_settings  *ls = gpiod_line_settings_new();
    struct gpiod_line_config    *lc = gpiod_line_config_new();
    struct gpiod_request_config *rc = gpiod_request_config_new();
    if (!ls || !lc || !rc) die("alloc line objs");

    // Inputs with pull-ups
    gpiod_line_settings_set_direction(ls, GPIOD_LINE_DIRECTION_INPUT);
    gpiod_line_settings_set_bias(ls, GPIOD_LINE_BIAS_PULL_UP);

    unsigned int offsets[2] = { CLK_OFFSET, DT_OFFSET };
    if (gpiod_line_config_add_line_settings(lc, offsets, 2, ls) < 0)
        die("gpiod_line_config_add_line_settings");
    gpiod_request_config_set_consumer(rc, "rotary");

    s_req = gpiod_chip_request_lines(s_chip, rc, lc);
    if (!s_req) die("gpiod_chip_request_lines");

    gpiod_line_settings_free(ls);
    gpiod_line_config_free(lc);
    gpiod_request_config_free(rc);

    s_lastClk = read_clk();
    printf("Rotary encoder initialized (chip=%s, clk=%d, dt=%d)\n",
         GPIO_CHIP_DEV, CLK_OFFSET, DT_OFFSET);
}

void Rotary_cleanup(void)
{
    if (s_req)  { gpiod_line_request_release(s_req); s_req  = NULL; }
    if (s_chip) { gpiod_chip_close(s_chip);          s_chip = NULL; }
    printf("Rotary encoder cleaned up\n");
}

// +1 for CW, -1 for CCW, 0 for none 
int Rotary_getChange(void)
{
    int clk = read_clk();
    int change = 0;

    // detect falling edge on CLK, decide direction via DT
    if (clk != s_lastClk && clk == 0) {
        int dt = read_dt();
        change = (dt != clk) ? +1 : -1;
    }
    s_lastClk = clk;
    return change;
}