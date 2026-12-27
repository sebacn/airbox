#include <stdlib.h>
#include <unity.h>

#include "tone.h"

#define RATE 32000
static int16_t buf[RATE * 2];
static tone_t tone;

void setUp(void) { tone_init(&tone, RATE); }
void tearDown(void) {}

static int peak(int ch)
{
    int p = 0;
    for (int i = 0; i < RATE; i++) {
        int v = abs(buf[2 * i + ch]);
        if (v > p) p = v;
    }
    return p;
}

static int rising_crossings(int ch)
{
    int n = 0;
    for (int i = 1; i < RATE; i++)
        if (buf[2 * (i - 1) + ch] < 0 && buf[2 * i + ch] >= 0) n++;
    return n;
}

/* Switch mode, let the fade finish, then capture one second. */
static void capture(tone_mode_t mode)
{
    tone_set_mode(&tone, mode);
    tone_render(&tone, buf, 2000);
    tone_render(&tone, buf, RATE);
}

static void test_both_channels_match(void)
{
    capture(TONE_BOTH);
    TEST_ASSERT_INT_WITHIN(1, 440, rising_crossings(0));
    TEST_ASSERT_INT_WITHIN(5, TONE_AMPLITUDE, peak(0));
    for (int i = 0; i < RATE; i++) TEST_ASSERT_EQUAL_INT16(buf[2 * i], buf[2 * i + 1]);
}

static void test_left_only(void)
{
    capture(TONE_LEFT);
    TEST_ASSERT_INT_WITHIN(1, 440, rising_crossings(0));
    TEST_ASSERT_EQUAL_INT(0, peak(1));
}

static void test_right_only(void)
{
    capture(TONE_RIGHT);
    TEST_ASSERT_EQUAL_INT(0, peak(0));
    TEST_ASSERT_INT_WITHIN(1, 660, rising_crossings(1));
}

static void test_silence(void)
{
    capture(TONE_SILENCE);
    TEST_ASSERT_EQUAL_INT(0, peak(0));
    TEST_ASSERT_EQUAL_INT(0, peak(1));
}

/* A 660 Hz tone at this level moves at most about 425 per sample. */
static void test_mode_changes_do_not_click(void)
{
    static const tone_mode_t order[] = {TONE_BOTH, TONE_LEFT, TONE_RIGHT, TONE_SILENCE, TONE_BOTH};
    int last[2] = {0, 0};
    for (size_t m = 0; m < sizeof order / sizeof order[0]; m++) {
        tone_set_mode(&tone, order[m]);
        tone_render(&tone, buf, 3001);
        for (int i = 0; i < 3001 * 2; i++) {
            TEST_ASSERT_INT_WITHIN(450, last[i & 1], buf[i]);
            last[i & 1] = buf[i];
        }
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_both_channels_match);
    RUN_TEST(test_left_only);
    RUN_TEST(test_right_only);
    RUN_TEST(test_silence);
    RUN_TEST(test_mode_changes_do_not_click);
    return UNITY_END();
}
