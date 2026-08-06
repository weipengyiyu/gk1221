/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include "pwm.h"

struct pwm_context {
    unsigned int chip;
    unsigned int channel;
    uint64_t period_ns;
};

#define PWM_MAX_CNT 5
#define PWM_PATH_MAX  60
#define PWM_CHN_MAX 8
#define PWM_ATTR_MAX 32
#define PWM_EXPORT_STAT_DELAY 100000  // ns, 100ms
#define PWM_EXPORT_STAT_RETRY_MAX 10

#define PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel)   \
    do { \
        if (chip < 0 || channel < 0) { \
            printf("invalid param chip %d, channel %d\n", chip, channel); \
            return PWM_ERROR_INVALID_ARG; \
        } \
    } while(0)

static struct pwm_context g_pwm_ctx[PWM_MAX_CNT] = {
    { -1, -1, 0 }, { -1, -1, 0 }, { -1, -1, 0 }, { -1, -1, 0 }, { -1, -1, 0 }
};

struct pwm_context *get_pwm_context(unsigned int chip, unsigned int channel)
{
    unsigned int i;

    for (i = 0; i < PWM_MAX_CNT; i++) {
        if (g_pwm_ctx[i].chip == chip && g_pwm_ctx[i].channel == channel) {
            break;
        }
    }
    return (i == PWM_MAX_CNT) ? NULL : &g_pwm_ctx[i];
}

static int pwm_read_attr(struct pwm_context *pwm, const char *attr_name, char *buf, size_t len)
{
    char path[PWM_PATH_MAX];
    int fd, ret_len;

    snprintf(path, sizeof(path), "/sys/class/pwm/pwmchip%u/pwm%u/%s", pwm->chip, pwm->channel, attr_name);
    if ((fd = open(path, O_RDONLY)) < 0) {
        printf("open attr %s error\n", attr_name);
        return PWM_ERROR_FILE_OPRATION;
    }
    if ((ret_len = read(fd, buf, len)) < 0) {
        printf("read attr %s error %d\n", attr_name, errno);
        close(fd);
        return PWM_ERROR_FILE_OPRATION;
    }

    if (close(fd) < 0) {
        printf("close attr error\n");
        return PWM_ERROR_FILE_OPRATION;
    }
    buf[ret_len] = '\0';

    return 0;
}

static int pwm_write_attr(struct pwm_context *pwm, const char *attr_name, const char *buf, size_t len)
{
    char path[PWM_PATH_MAX];
    int fd;

    snprintf(path, sizeof(path), "/sys/class/pwm/pwmchip%u/pwm%u/%s", pwm->chip, pwm->channel, attr_name);
    if ((fd = open(path, O_WRONLY)) < 0) {
        printf("open attr %s error\n", attr_name);
        return PWM_ERROR_FILE_OPRATION;
    }
    if (write(fd, buf, len) < 0) {
        printf("write attr %s error %d\n", attr_name, errno);
        close(fd);
        return PWM_ERROR_FILE_OPRATION;
    }
    if (close(fd) < 0) {
        printf("close attr error\n");
        return PWM_ERROR_FILE_OPRATION;
    }

    return 0;
}

int pwm_open(unsigned int chip, unsigned int channel)
{
    char path[PWM_PATH_MAX];
    char buf[PWM_CHN_MAX];
    int fd, len, retry;
    struct stat stat_buf;
    int ret, i;

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    if (get_pwm_context(chip, channel) != NULL) {
        printf("chip %d, channel %d is opened\n", chip, channel);
        return PWM_ERROR_IS_OPENED;
    }

    for (i = 0; i < PWM_MAX_CNT; i++) {
        if (g_pwm_ctx[i].channel == -1) {
            break;
        }
    }
    if (i == PWM_MAX_CNT) {
        printf("buffer full\n");
        return PWM_ERROR_BUFFER_FULL;
    }

    snprintf(path, sizeof(path), "/sys/class/pwm/pwmchip%u/pwm%u", chip, channel);

    /* check pwm channel exists */
    if (stat(path, &stat_buf) < 0) {
        /* export channel */
        snprintf(path, sizeof(path), "/sys/class/pwm/pwmchip%u/export", chip);
        len = snprintf(buf, sizeof(buf), "%u\n", channel);
        if ((fd = open(path, O_WRONLY)) < 0) {
            printf("open export error\n");
            return PWM_ERROR_FILE_OPRATION;
        }
        if (write(fd, buf, len) < 0) {
            printf("export channel %d error %d\n", channel, errno);
            close(fd);
            return PWM_ERROR_FILE_OPRATION;
        }
        if (close(fd) < 0) {
            printf("close export error\n");
            return PWM_ERROR_FILE_OPRATION;
        }

        for (retry = 0; retry < PWM_EXPORT_STAT_RETRY_MAX; retry++) {
            if ((ret = stat(path, &stat_buf)) < 0 && errno != ENOENT) {
                printf("open pwmchip%d channel %d error\n", chip, channel);
                return PWM_ERROR_FILE_OPRATION;
            } else if (ret == 0) {
                break;
            }
            usleep(PWM_EXPORT_STAT_DELAY);
        }
        if (retry == PWM_EXPORT_STAT_RETRY_MAX) {
            printf("open pwmchip%d channel %d error\n", chip, channel);
            return PWM_ERROR_FILE_OPRATION;
        }

        /* wait period writable */
        snprintf(path, sizeof(path), "/sys/class/pwm/pwmchip%u/pwm%u/period", chip, channel);
        for (retry = 0; retry < PWM_EXPORT_STAT_RETRY_MAX; retry++) {
            if ((fd = open(path, O_WRONLY)) < 0) {
                if (errno != EACCES || (errno == EACCES && retry == PWM_EXPORT_STAT_RETRY_MAX - 1)) {
                    printf("open pwmchip%d channel %d period error\n", chip, channel);
                    return PWM_ERROR_FILE_OPRATION;
                }
            } else {
                close(fd);
                break;
            }
            usleep(PWM_EXPORT_STAT_DELAY);
        }
    }

    g_pwm_ctx[i].chip = chip;
    g_pwm_ctx[i].channel = channel;

    ret = pwm_get_period_ns(chip, channel, &g_pwm_ctx[i].period_ns);
    if (ret < 0) {
        return ret;
    }

    return 0;
}

int pwm_close(unsigned int chip, unsigned int channel)
{
    struct pwm_context *pwm = NULL;
    char path[PWM_PATH_MAX];
    char buf[PWM_CHN_MAX];
    int fd, len;

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    pwm = get_pwm_context(chip, channel);
    if (pwm == NULL) {
        printf("chip %d, channel %d not opened\n", chip, channel);
        return PWM_ERROR_NOT_OPENED;
    }

    /* Unexport the PWM */
    snprintf(path, sizeof(path), "/sys/class/pwm/pwmchip%u/unexport", pwm->chip);
    len = snprintf(buf, sizeof(buf), "%u\n", pwm->channel);
    if ((fd = open(path, O_WRONLY)) < 0) {
        printf("open unexport error\n");
        return PWM_ERROR_FILE_OPRATION;
    }

    if (write(fd, buf, len) < 0) {
        printf("write unexport chip %d channel %d error %d\n", pwm->chip, pwm->channel, errno);
        close(fd);
        return PWM_ERROR_FILE_OPRATION;
    }

    if (close(fd) < 0) {
        printf("close unexport error\n");
        return PWM_ERROR_FILE_OPRATION;
    }

    pwm->chip = -1;
    pwm->channel = -1;
    pwm->period_ns = 0;

    return 0;
}

int pwm_enable(unsigned int chip, unsigned int channel)
{
    struct pwm_context *pwm = NULL;

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    pwm = get_pwm_context(chip, channel);
    if (pwm == NULL) {
        printf("chip %d, channel %d not opened\n", chip, channel);
        return PWM_ERROR_NOT_OPENED;
    }

    return pwm_write_attr(pwm, "enable", "1\n", 2);
}

int pwm_disable(unsigned int chip, unsigned int channel)
{
    struct pwm_context *pwm = NULL;

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    pwm = get_pwm_context(chip, channel);
    if (pwm == NULL) {
        printf("chip %d, channel %d not opened\n", chip, channel);
        return PWM_ERROR_NOT_OPENED;
    }

    return pwm_write_attr(pwm, "enable", "0\n", 2);
}

int pwm_get_enabled(unsigned int chip, unsigned int channel, bool *enabled)
{
    struct pwm_context *pwm = NULL;
    char buf[2];
    int ret;

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    pwm = get_pwm_context(chip, channel);
    if (pwm == NULL) {
        printf("chip %d, channel %d not opened\n", chip, channel);
        return PWM_ERROR_NOT_OPENED;
    }

    ret = pwm_read_attr(pwm, "enable", buf, sizeof(buf));
    if (ret < 0) {
        return ret;
    }

    if (buf[0] == '0') {
        *enabled = false;
    } else if (buf[0] == '1') {
        *enabled = true;
    } else {
        return PWM_ERROR_INVALID_VALUE;
    }

    return 0;
}

int pwm_get_period_ns(unsigned int chip, unsigned int channel, uint64_t *period_ns)
{
    struct pwm_context *pwm = NULL;
    char buf[PWM_ATTR_MAX];
    int ret;
    uint64_t value;

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    pwm = get_pwm_context(chip, channel);
    if (pwm == NULL) {
        printf("chip %d, channel %d not opened\n", chip, channel);
        return PWM_ERROR_NOT_OPENED;
    }

    ret = pwm_read_attr(pwm, "period", buf, sizeof(buf));
    if (ret < 0) {
        return ret;
    }

    errno = 0;
    value = strtoul(buf, NULL, 10);
    if (errno != 0) {
        return PWM_ERROR_INVALID_VALUE;
    }

    pwm->period_ns = value;
    *period_ns = value;

    return 0;
}

int pwm_get_duty_cycle_ns(unsigned int chip, unsigned int channel, uint64_t *duty_cycle_ns)
{
    struct pwm_context *pwm = NULL;
    char buf[PWM_ATTR_MAX];
    int ret;
    uint64_t value;

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    pwm = get_pwm_context(chip, channel);
    if (pwm == NULL) {
        printf("chip %d, channel %d not opened\n", chip, channel);
        return PWM_ERROR_NOT_OPENED;
    }

    ret = pwm_read_attr(pwm, "duty_cycle", buf, sizeof(buf));
    if (ret < 0) {
        return ret;
    }

    errno = 0;
    value = strtoul(buf, NULL, 10);
    if (errno != 0) {
        return PWM_ERROR_INVALID_VALUE;
    }

    *duty_cycle_ns = value;

    return 0;
}

int pwm_get_polarity(unsigned int chip, unsigned int channel, pwm_polarity_t *polarity)
{
    struct pwm_context *pwm = NULL;
    int ret;
    char buf[PWM_ATTR_MAX];

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    pwm = get_pwm_context(chip, channel);
    if (pwm == NULL) {
        printf("chip %d, channel %d not opened\n", chip, channel);
        return PWM_ERROR_NOT_OPENED;
    }

    ret = pwm_read_attr(pwm, "polarity", buf, sizeof(buf));
    if (ret < 0) {
        return ret;
    }

    if (strcmp(buf, "normal\n") == 0) {
        *polarity = PWM_POLARITY_NORMAL;
    } else if (strcmp(buf, "inversed\n") == 0) {
        *polarity = PWM_POLARITY_INVERSED;
    } else {
        return PWM_ERROR_INVALID_VALUE;
    }

    return 0;
}

int pwm_set_period_ns(unsigned int chip, unsigned int channel, uint64_t period_ns)
{
    struct pwm_context *pwm = NULL;
    char buf[PWM_ATTR_MAX];
    int len, ret;

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    pwm = get_pwm_context(chip, channel);
    if (pwm == NULL) {
        printf("chip %d, channel %d not opened\n", chip, channel);
        return PWM_ERROR_NOT_OPENED;
    }

    len = snprintf(buf, sizeof(buf), "%" PRId64 "\n", period_ns);
    ret = pwm_write_attr(pwm, "period", buf, len);
    if (ret < 0) {
        return ret;
    }

    /* Cache the period for fast duty cycle updates */
    pwm->period_ns = period_ns;

    return 0;
}

int pwm_set_duty_cycle_ns(unsigned int chip, unsigned int channel, uint64_t duty_cycle_ns)
{
    struct pwm_context *pwm = NULL;
    char buf[PWM_ATTR_MAX];
    int len;

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    pwm = get_pwm_context(chip, channel);
    if (pwm == NULL) {
        printf("chip %d, channel %d not opened\n", chip, channel);
        return PWM_ERROR_NOT_OPENED;
    }

    len = snprintf(buf, sizeof(buf), "%" PRId64 "\n", duty_cycle_ns);

    return pwm_write_attr(pwm, "duty_cycle", buf, len);
}

int pwm_set_polarity(unsigned int chip, unsigned int channel, pwm_polarity_t polarity)
{
    struct pwm_context *pwm = NULL;
    const char *buf;

    PWM_CHECK_PARAM_RET_INVALID_ARG(chip, channel);

    pwm = get_pwm_context(chip, channel);
    if (pwm == NULL) {
        printf("chip %d, channel %d not opened\n", chip, channel);
        return PWM_ERROR_NOT_OPENED;
    }

    if (polarity == PWM_POLARITY_NORMAL) {
        buf = "normal\n";
    } else if (polarity == PWM_POLARITY_INVERSED) {
        buf = "inversed\n";
    } else {
        return PWM_ERROR_INVALID_VALUE;
    }

    return pwm_write_attr(pwm, "polarity", buf, strlen(buf));
}
