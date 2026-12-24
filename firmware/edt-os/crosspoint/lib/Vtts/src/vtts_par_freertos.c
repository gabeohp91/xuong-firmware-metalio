/* SPDX-License-Identifier: Apache-2.0 */
/* Sửa đổi cho firmware Metalio E-Ink 4 Plus (12/2026), xem DOI_KHAC.md; bản gốc: vtts v0.13.0. */
/* vtts_par_freertos.c -- chia việc hai nhân trên ESP32-S31 (rút gọn từ ports/freertos/vtts_par_freertos.c).
 *
 * Chỉ nhân 1 của S31 có PIE, và FreeRTOS dời hẳn sang nhân 1 tác vụ nào lỡ chạy lệnh PIE ở nhân 0. Nơi gọi
 * chạy ở một nhân (nên là nhân 1), tác vụ phụ ghim ở nhân kia; ở nhân 0 các phép nhân int8 đi đường C thuần.
 * Hai nhân nhanh chậm khác nhau nên không chia cố định: nơi gọi nhận khối từ đầu [0, n), tác vụ phụ nhận
 * từng mục từ cuối cho tới khi gặp nhau. Mỗi mục do một nhân tính, nên kết quả không phụ thuộc cách chia. */
#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif
#if CONFIG_IDF_TARGET_ESP32S31
#include "vtts_par.h"
#include "vtts_port.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static struct {
    SemaphoreHandle_t go, done;
    vtts_par_fn fn;
    void *ctx;
    int ready, quit;
} s_par;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static int s_front, s_back; /* mục chưa ai nhận: [s_front, s_back) */

/* nhận tối đa `want` mục từ đầu (nơi gọi) hoặc một mục từ cuối (tác vụ phụ); 0 khi hết */
static int claim(int front, int want, int *lo) {
    int got = 0;
    portENTER_CRITICAL(&s_mux);
    int left = s_back - s_front;
    if (left > 0) {
        got = front ? (want < left ? want : left) : 1;
        if (front) { *lo = s_front; s_front += got; }
        else { s_back -= got; *lo = s_back; }
    }
    portEXIT_CRITICAL(&s_mux);
    return got;
}

static void par_worker(void *arg) {
    (void)arg;
    for (;;) {
        xSemaphoreTake(s_par.go, portMAX_DELAY);
        if (s_par.quit) break;
        int lo;
        while (claim(0, 1, &lo)) s_par.fn(lo, lo + 1, s_par.ctx);
        xSemaphoreGive(s_par.done);
    }
    xSemaphoreGive(s_par.done);
    vTaskDelete(NULL);
}

int vtts_par_mo(int uu_tien) {
    if (s_par.ready) return 1;
    s_par.quit = 0;
    s_par.go = xSemaphoreCreateBinary();
    s_par.done = xSemaphoreCreateBinary();
    if (uu_tien < 1) uu_tien = (int)uxTaskPriorityGet(NULL);
    if (s_par.go && s_par.done &&
        xTaskCreatePinnedToCore(par_worker, "vtts_par", 4096, NULL, (UBaseType_t)uu_tien, NULL, !xPortGetCoreID()) == pdPASS)
        return s_par.ready = 1;
    if (s_par.go) vSemaphoreDelete(s_par.go);
    if (s_par.done) vSemaphoreDelete(s_par.done);
    s_par.go = s_par.done = NULL;
    return 0; /* thiếu RAM: chạy một nhân, vẫn đúng, chậm hơn */
}

void vtts_par_dong(void) {
    if (!s_par.ready) return;
    s_par.ready = 0;
    s_par.quit = 1;
    xSemaphoreGive(s_par.go);
    xSemaphoreTake(s_par.done, portMAX_DELAY);
    vSemaphoreDelete(s_par.go);
    vSemaphoreDelete(s_par.done);
    s_par.go = s_par.done = NULL;
}

void vtts_par_run(vtts_par_fn fn, int n, void *ctx) {
    if (!s_par.ready || n < 16) { fn(0, n, ctx); return; }
    s_par.fn = fn;
    s_par.ctx = ctx;
    s_front = 0;
    s_back = n;
    xSemaphoreGive(s_par.go);
    int lo, got, block = n / 16 > 1 ? n / 16 : 1;
    while ((got = claim(1, block, &lo))) fn(lo, lo + got, ctx);
    xSemaphoreTake(s_par.done, portMAX_DELAY);
}
#else
#include "vtts_par.h"
int vtts_par_mo(int uu_tien) { (void)uu_tien; return 0; }
void vtts_par_dong(void) {}
#endif
