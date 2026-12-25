#pragma once
namespace kg {
void khoiDongMay(); void vongLap(); unsigned long nhanRoi(); void danhThuc();
void veManCho(bool tat = false);  // vẽ màn chờ vào khung; tat: máy sắp tắt hẳn
// ngu, tatSau: phút. wifi: giây không dùng thì nghỉ, 0 là không. ranh: mili giây ngơi tay thì hạ xung.
// anhNho: số trang ảnh nhỏ dựng sẵn bên cạnh trang đang xem.
// san: số trang dựng sẵn lúc ngơi tay. gach: gạch chân câu đang nghe. dem: đếm trước số trang cả cuốn lúc rảnh.
struct MucPin { const char *ten, *mo; int ngu, tatSau, wifi; unsigned ranh; int san; bool gach, dem; int anhNho; };
extern const MucPin MUC_PIN[3];
constexpr int PIN_YEU = 15;   // còn từng này phần trăm trở xuống thì chạy như mức Bền
int mucDung();                // mức đang có hiệu lực: cắm sạc thì như Nhanh, pin yếu thì như Bền, còn lại là mức đã chọn. Hai mốc giờ ngủ, tắt không đổi theo
int dongPin(int i);     // mA trung bình đo từ chip pin: 0 lúc dùng, 1 ở màn chờ, 2 lúc bật Wi-Fi; 0 là chưa đo
bool napHinhNen(); bool datAnhNen(const std::string& d); void nhipNguon();       // ngủ, tắt máy, đèn theo giờ, pin cạn
}
