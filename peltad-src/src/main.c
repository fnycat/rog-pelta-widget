#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>

#include <hidapi/hidapi.h>

#define MAX_STR 255
#define REPORT_ID 0xcc
#define REPORT_LEN 64

#define POWER_CMD 0x07
#define POLL_INTERVAL 5

hid_device* g_handle = NULL;

int pelta_write(const uint8_t* payload, size_t len) {
    if (!g_handle) {
        fprintf(stderr, "device uninitialized, cannot write\n");
        return -1;
    }

    if (!payload) {
        fprintf(stderr, "write payload was null\n");
        return -1;
    }

    if (len > REPORT_LEN) {
        fprintf(stderr, "write payload too large (%li > %i)\n", len, REPORT_LEN);
        return -1;
    }

    uint8_t wbuf[REPORT_LEN + 1];
    memset(wbuf, 0x0, REPORT_LEN + 1);

    wbuf[0] = REPORT_ID;

    // SAFETY: We already verified that the payload fits within the bounds of the array.
    memcpy(wbuf + 1, payload, len);

    int ret = hid_write(g_handle, wbuf, REPORT_LEN + 1);
    if (ret == -1) {
        const wchar_t* reason = hid_error(NULL);
        fprintf(stderr, "failed to write payload to device: %ls\n", reason);
        return -1;
    }

    return 0;
}

int pelta_drain() {
    if (!g_handle) {
        fprintf(stderr, "device uninitialized, cannot drain\n");
        return -1;
    }

    uint8_t buf[REPORT_LEN + 1];
    while (hid_read_timeout(g_handle, buf, REPORT_LEN + 1, 0) > 0);

    return 0;
}

// Caller is responsible for freeing the returned memory.  
uint8_t* pelta_transact(const uint8_t* payload, size_t len, const uint8_t* match, size_t match_len, int timeout_milliseconds, size_t* nread_out) {
    if (!g_handle) {
        fprintf(stderr, "device uninitialized, cannot transact\n");
        return NULL;
    }

    if (!payload) {
        fprintf(stderr, "transact payload was null\n");
        return NULL;
    }

    if (!match) {
        fprintf(stderr, "transact match was null\n");
        return NULL;
    }

    int ret = pelta_drain();
    if (ret != 0) {
        return NULL;
    }

    ret = pelta_write(payload, len);
    if (ret != 0) {
        return NULL;
    }

    struct timespec tp;
    clock_gettime(CLOCK_MONOTONIC, &tp);

    long end_ns = tp.tv_nsec * 10e6 * timeout_milliseconds;
    int rem_timeout_ms = timeout_milliseconds;

    uint8_t readbuf[REPORT_LEN + 1];
    do {
        int nread = hid_read_timeout(g_handle, readbuf, REPORT_LEN + 1, rem_timeout_ms);
        if (readbuf[0] == REPORT_ID && memcmp(readbuf + 1, match, match_len) == 0) {
            // we found a match
            uint8_t* retbuf = malloc(nread);
            if (!retbuf) {
                fprintf(stderr, "failed to allocate buffer for transact result\n");
                return NULL;
            }

            memcpy(retbuf, readbuf, nread);

            *nread_out = nread;
            return retbuf;
        }

        clock_gettime(CLOCK_MONOTONIC, &tp);
        rem_timeout_ms = (end_ns - tp.tv_nsec) / 10e6;
    } while(rem_timeout_ms > 0);

    return NULL;
}

uint8_t* pelta_get(uint8_t cmd, const uint8_t* data, size_t len, size_t* nread_out) {
    if (!g_handle) {
        fprintf(stderr, "device uninitialized, cannot get\n");
        return NULL;
    }

    if (len > REPORT_LEN - 1) {
        fprintf(stderr, "get command payload too large (%li > %i)\n", len, REPORT_LEN - 1);
        return NULL;
    }

    uint8_t request[REPORT_LEN + 1];
    request[0] = 0x12;
    request[1] = cmd;

    if (len > 0) {
        if (data) {
            memcpy(request + 2, data, len);
        } else {
            fprintf(stderr, "get len was nonzero but payload was null\n");
            return NULL;
        }
    }

    return pelta_transact(request, 2 + len, request, 2 + len, 1000, nread_out);
}

uint8_t* pelta_put(uint8_t group, uint8_t cmd, const uint8_t* payload, size_t len, size_t* nread_out) {
    if (!g_handle) {
        fprintf(stderr, "device uninitialized, cannot put\n");
        return NULL;
    }

    if (len > REPORT_LEN - 3) {
        fprintf(stderr, "put command payload too large (%li > %i)\n", len, REPORT_LEN - 3);
        return NULL;
    }

    uint8_t request[REPORT_LEN + 1];
    request[0] = group;
    request[1] = cmd;
    request[2] = 0;
    request[3] = 0;
    
    if (len > 0) {
        if (payload) {
            memcpy(request + 4, payload, len);
        } else {
            fprintf(stderr, "put len was nonzero but payload was null\n");
            return NULL;
        }
    }

    uint8_t match[REPORT_LEN + 1];
    match[0] = group;
    match[1] = cmd;

    return pelta_transact(request, 4 + len, match, 2, 1000, nread_out);
}

int pelta_get_battery() {
    if (!g_handle) {
        fprintf(stderr, "device uninitialized, cannot get power info\n");
        return -1;
    }

    size_t nread = 0;
    uint8_t* payload = pelta_get(POWER_CMD, NULL, 0, &nread);
    if (!payload) {
        fprintf(stderr, "failed to get power info\n");
        return -1;
    }

    if (nread < 4) {
        fprintf(stderr, "received too few bytes for power info\n");
        free(payload);
        return -1;
    }

    int charge = (int)*(payload + 6);
    // *info = *(pelta_pwrinfo*)(payload + 5);

    free(payload);
    return charge;
}

int main() {
    int ret = hid_init();
    if (ret == -1) {
        const wchar_t* reason = hid_error(NULL);
        fprintf(stderr, "failed to initialize HIDAPI: %ls\n", reason);
        return 1;
    }

    struct hid_device_info* devices = hid_enumerate(0x0b05, 0x1b84);
    if (!devices) {
        const wchar_t* reason = hid_error(NULL);
        fprintf(stderr, "failed to enumerate devices: %ls\n", reason);
        hid_exit();
        return 1;
    }

    struct hid_device_info* currdev = devices;
    while (currdev != NULL) {
        g_handle = hid_open(currdev->vendor_id, currdev->product_id, currdev->serial_number);
        if (!g_handle) {
            const wchar_t* reason = hid_error(NULL);
            fprintf(stderr, "failed to open device: %ls\n", reason);
            hid_free_enumeration(devices);
            hid_exit();
            return 1;
        }

        currdev = currdev->next;
    }
    hid_free_enumeration(devices);

    wchar_t vendorstr[MAX_STR];
    ret = hid_get_manufacturer_string(g_handle, vendorstr, MAX_STR);
    if (ret == -1) {
        const wchar_t* reason = hid_error(g_handle);
        fprintf(stderr, "failed to get vendor string: %ls\n", reason);
        hid_close(g_handle);
        hid_exit();
        return 1;
    }

    wchar_t productstr[MAX_STR];
    ret = hid_get_product_string(g_handle, productstr, MAX_STR);
    if (ret == -1) {
        const wchar_t* reason = hid_error(g_handle);
        fprintf(stderr, "failed to get device product string: %ls\n", reason);
        hid_close(g_handle);
        hid_exit();
        return 1;
    }

    // Print battery info to stdout every minute
    while (true) {
        ret = pelta_get_battery();
        if (ret >= 0 && ret <= 100) {
            printf("%i%%\n", ret);
        } else {
            // the headset probably disconnected
            printf("Disconnected\n");
        }
        fflush(stdout);

        sleep(POLL_INTERVAL);
    }

    hid_close(g_handle);
    hid_exit();
    return 0;
}