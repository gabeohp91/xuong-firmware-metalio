#pragma once
namespace kg {
void khoiDongMay(); void vongLap(); unsigned long nhanRoi(); void danhThuc();
void veManCho(bool tat = false);  // vẽ màn chờ vào khung; tat: máy sắp tắt hẳn
struct MucPin { const char *ten, *mo; int ngu, tatSau, wifi; unsigned ranh; };  // phút, phút, giây Wi-Fi không dùng thì nghỉ (0 là không), mili giây ngơi tay thì hạ xung
extern const MucPin MUC_PIN[3];
int dongPin(int i);     // mA trung bình đo từ chip pin: 0 lúc dùng, 1 ở màn chờ, 2 lúc bật Wi-Fi; 0 là chưa đo
void napHinhNen(); void nhipNguon();       // ngủ, tắt máy, đèn theo giờ, pin cạn
}
