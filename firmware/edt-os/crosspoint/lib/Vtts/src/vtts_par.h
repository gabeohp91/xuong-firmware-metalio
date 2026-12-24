/* SPDX-License-Identifier: Apache-2.0 */
/* vtts_par.h -- mở, đóng tác vụ phụ chạy ở nhân còn lại (thêm cho firmware Metalio E-Ink 4 Plus). */
#ifndef VTTS_PAR_H
#define VTTS_PAR_H
#ifdef __cplusplus
extern "C" {
#endif
/* Tạo tác vụ phụ ở nhân khác nhân đang gọi (stack 4 KB RAM trong). uu_tien < 1: theo tác vụ đang gọi.
 * Trả 1 khi chạy được hai nhân, 0 khi chỉ một nhân (kết quả tiếng như nhau). */
int vtts_par_mo(int uu_tien);
/* Trả tác vụ phụ và stack của nó. Không gọi khi đang tổng hợp. */
void vtts_par_dong(void);
#ifdef __cplusplus
}
#endif
#endif
