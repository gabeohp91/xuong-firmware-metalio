-- Phép kiểm tự động cho các công cụ: bấm như người dùng qua bảng `may` giả, rồi soi dữ liệu công cụ tự cất.
local kho, nuts, hop, ds
local function moi_may()
  kho = kho or {}
  may = {rong = 684, cao = 1216, taytrai = false,
    chu = function(x, y, s, k) assert(type(x) == "number" and type(y) == "number" and s ~= nil); return 10 end, chunhieu = function() return 0 end, rongchu = function() return 50 end,
    o = function(x, y, w, h) assert(w > 0 and h > 0 and x >= 0 and y >= 0 and x + w <= 684 and y + h <= 1216, "hộp ra ngoài màn") end, doan = function(a, b, c, d) assert(a and b and c and d) end, tron = function(a, b, c) assert(a and b and c) end, hinh = function() end, qr = function() return true end,
    nut = function(x, y, w, h, f, t) assert(x >= 0 and y >= 190 and x + w <= 684 and y + h <= 1216, "nút ra ngoài màn: " .. x .. "," .. y); nuts[#nuts + 1] = {x = x, y = y, w = w, h = h, f = f, giu = t and t.giu, chu = t and (t.chu or t.hinh)} end,
    velai = function() end, bao = function() end, lui = function() end, go = function(_, _, f) hop = f end, chon = function(_, d, f) ds = d; hop = f end, hoi = function(_, _, _, f) hop = f end,
    luu = function(k, v) assert(type(v) ~= "table"); kho[k] = v end, doc = function(k, m) if kho[k] == nil then return m end; return kho[k] end,
    ngay = function() return {ngay = 24, thang = 12, nam = 2026, gio = 9, phut = 5, thu = 4} end, amlich = function() return 16, 11 end, tich = function() return 0 end, hen = function() end}
end
local function mo(ten, giu) if not giu then kho = {} end; moi_may(); phim, vuot, ve = nil, nil, nil; nuts, hop = {}, nil; local f = assert(loadfile(THUMUC .. "/" .. ten .. ".lua")); f(); nuts = {}; ve() end
local function lai() nuts = {}; ve() end
local function bam(c) for _, n in ipairs(nuts) do if n.chu == c then n.f(); lai(); return end end; error("không có nút " .. c) end
local function cham(x, y) for i = #nuts, 1, -1 do local n = nuts[i]; if x >= n.x and y >= n.y and x < n.x + n.w and y < n.y + n.h then n.f(); lai(); return end end; error("không có nút ở " .. x .. "," .. y) end
local function dat(ok, s) if not ok then error(s, 2) end end

-- Sudoku: đếm số lời giải của đề bằng vét cạn, phải đúng một
local function soLoiGiai(s)
  local t, h, c, k = {}, {}, {}, {}
  for i = 0, 8 do h[i], c[i], k[i] = 0, 0, 0 end
  for i = 1, 81 do local v = tonumber(s:sub(i, i)); t[i] = v; if v > 0 then local y, x = (i - 1) // 9, (i - 1) % 9; h[y] = h[y] | 1 << v; c[x] = c[x] | 1 << v; k[y // 3 * 3 + x // 3] = k[y // 3 * 3 + x // 3] | 1 << v end end
  local n = 0
  local function thu()
    local tot, it, mt = nil, 10, 0
    for i = 1, 81 do if t[i] == 0 then local y, x = (i - 1) // 9, (i - 1) % 9; local m, d = h[y] | c[x] | k[y // 3 * 3 + x // 3], 0; for v = 1, 9 do if m & 1 << v == 0 then d = d + 1 end end; if d < it then tot, it, mt = i, d, m end end end
    if not tot then n = n + 1; return end
    local y, x = (tot - 1) // 9, (tot - 1) % 9; local b = y // 3 * 3 + x // 3
    for v = 1, 9 do if mt & 1 << v == 0 and n < 2 then t[tot] = v; h[y] = h[y] | 1 << v; c[x] = c[x] | 1 << v; k[b] = k[b] | 1 << v; thu(); t[tot] = 0; h[y] = h[y] & ~(1 << v); c[x] = c[x] & ~(1 << v); k[b] = k[b] & ~(1 << v) end end
  end
  thu(); return n
end
local trong = {}
for m = 1, 3 do trong[m] = {99, 0}
  for _ = 1, 25 do mo("Sudoku"); bam("Ván mới"); hop(m); lai(); local de, g = kho.de, kho.giai; dat(#de == 81, "đề thiếu ô"); local _, z = de:gsub("0", ""); trong[m][1] = math.min(trong[m][1], z); trong[m][2] = math.max(trong[m][2], z); dat(soLoiGiai(de) == 1, "đề có nhiều lời giải"); dat(soLoiGiai(g) == 1, "lời giải sai") end end
print("Sudoku: 75 đề, đề nào cũng đúng một lời giải; số ô trống dễ " .. table.concat(trong[1], "-") .. ", vừa " .. table.concat(trong[2], "-") .. ", khó " .. table.concat(trong[3], "-"))
do mo("Sudoku"); for i = 1, 81 do if kho.de:sub(i, i) == "0" then hop = nil; cham(40 + (i - 1) % 9 * 67 + 30, 206 + (i - 1) // 9 * 67 + 30); bam(kho.giai:sub(i, i)) end end; dat(hop, "giải đủ mà không báo xong"); local d = kho.dien; mo("Sudoku", true); dat(kho.dien == d, "mở lại mất bài"); print("Sudoku: điền đủ thì báo xong, mở lại còn nguyên") end

-- 2048: chơi ngẫu nhiên tới hết, tổng các ô phải tăng đúng 2 hoặc 4 mỗi nước
do local H, vong, cao = {"trai", "phai", "len", "xuong"}, 0, 0
  for _ = 1, 30 do mo("2048"); hop = nil; local function tong() local t = 0; for v in kho.ban:gmatch("%d+") do t = t + v end; return t end; local t = tong()
    for _ = 1, 5000 do if vuot(H[math.random(4)]) then vong = vong + 1; lai(); local s = tong(); dat(s - t == 2 or s - t == 4, "tổng sai"); t = s end; if hop then break end end; dat(hop, "hết nước mà không báo"); cao = math.max(cao, kho.nhat) end
  print("2048: 30 ván, " .. vong .. " nước, điểm cao nhất " .. cao) end

-- Xếp số: ván nào cũng giải được (kiểm chẵn lẻ), đẩy không làm mất ô
for _ = 1, 100 do mo("Xếp số 15"); local o = {}; for v in kho.o:gmatch("%d+") do o[#o + 1] = tonumber(v) end; local n, h = 0, 0; for i = 1, 16 do if o[i] == 0 then h = (i - 1) // 4 else for j = i + 1, 16 do if o[j] ~= 0 and o[j] < o[i] then n = n + 1 end end end end; dat((n + h) % 2 == 1, "ván không giải được"); for _ = 1, 20 do vuot(({"trai", "phai", "len", "xuong"})[math.random(4)]) end; local c = {}; for v in kho.o:gmatch("%d+") do c[tonumber(v)] = true end; for i = 0, 15 do dat(c[i], "mất ô " .. i) end end
print("Xếp số 15: 100 ván đều giải được")

-- Dò mìn: ô đầu không bao giờ trúng mìn, số mìn đúng, mở hết ô sạch thì thắng
do local thang = 0
  for l = 1, 60 do local m = l % 3 + 1; mo("Dò mìn"); bam("Ván mới"); hop(m); lai(); local i = math.random(80); cham(38 + (i - 1) % 8 * 76 + 9, 270 + (i - 1) // 8 * 76 + 9); dat(kho.het ~= "thua", "chết ngay nước đầu"); local _, n = kho.min:gsub("1", ""); dat(n == ({9, 13, 18})[m], "sai số mìn")
    for k = 1, 80 do if kho.min:sub(k, k) == "0" and kho.mo:sub(k, k) == "0" and kho.het == "" then cham(38 + (k - 1) % 8 * 76 + 9, 270 + (k - 1) // 8 * 76 + 9) end end; dat(kho.het == "thang", "mở hết mà không thắng"); thang = thang + 1 end
  print("Dò mìn: " .. thang .. " ván, ô đầu luôn an toàn") end

-- Ca rô: máy chặn bốn quân và thắng người đi bừa
do local may_, ng = 0, 0
  for _ = 1, 40 do mo("Cờ ca rô"); for _ = 1, 60 do local s = kho.nuoc or ""; local co = {}; local n = 0; for v in s:gmatch("%d+") do co[tonumber(v)] = true; n = n + 1 end; local i; repeat i = math.random(120) until not co[i]; cham(32 + (i - 1) % 10 * 62 + 20, 270 + (i - 1) // 10 * 62 + 20); local m = 0; for _ in kho.nuoc:gmatch("%d+") do m = m + 1 end; if m == n then may_ = may_ + 1; break elseif m == n + 1 then ng = ng + 1; break end end end
  dat(may_ >= 38, "máy yếu quá: " .. may_); print("Ca rô: đấu 40 ván với người đi bừa, máy thắng " .. may_) end

-- Ô ăn quan: tổng quân không đổi (50 dân, 2 quan = 70 điểm), ván nào cũng kết thúc
do local th, thua, hoa, dai = 0, 0, 0, 0
  for _ = 1, 200 do mo("Ô ăn quan"); local luot = 0
    local function kiem() local t = 0; for v in kho.d:gmatch("%d+") do t = t + v end; for c in kho.q:gmatch("1") do t = t + 10 end; local a, b = kho.an:match("(-?%d+),(-?%d+)"); dat(t + a + b == 70, "mất quân: " .. t + a + b); return tonumber(a), tonumber(b), t end
    while not kho.tin:find("tàn dân") do luot = luot + 1; dat(luot < 400, "ván không dứt"); for _ = 1, math.random(5) do phim("sau") end; lai(); bam(math.random(2) == 1 and "Rải sang trái" or "Rải sang phải"); kiem() end
    local a, b, t = kiem(); dat(t == 0, "tàn mà còn quân"); dai = math.max(dai, luot); if a > b then th = th + 1 elseif a < b then thua = thua + 1 else hoa = hoa + 1 end end
  print("Ô ăn quan: 200 ván đi bừa, máy thắng " .. thua .. ", người " .. th .. ", hoà " .. hoa .. "; dài nhất " .. dai .. " lượt, không mất quân") end

-- Đổi đơn vị
do local goc = nil; local function kq(n, a, b, s) kho = {nhom = n, tu = a, den = b}; mo("Đổi đơn vị", true); bam("C"); local cu = may.chu; for c in s:gmatch("[%d,]") do bam(c) end; local r = {}; may.chu = function(_, _, t) r[#r + 1] = t; return 1 end; nuts = {}; ve(); may.chu = cu; return r[3] end
  for _, t in ipairs({{1, 7, 2, "1", "27,7778"}, {1, 2, 1, "3,5", "1.260"}, {2, 5, 2, "10", "25,4"}, {4, 4, 1, "2", "75"}, {4, 5, 3, "1", "8,2943"}, {6, 1, 2, "37", "98,6"}, {6, 2, 1, "212", "100"}, {3, 6, 3, "1234", "1.234.000"}, {2, 1, 4, "1", "0,000001"}}) do local k = kq(t[1], t[2], t[3], t[4]); dat(k == t[5], "đổi sai: " .. t[4] .. " ra " .. tostring(k) .. ", đúng là " .. t[5]) end
  print("Đổi đơn vị: 9 phép đúng") end
-- Việc cần làm
do mo("Việc cần làm"); for i = 1, 9 do bam("Thêm việc"); hop("Việc " .. i); lai() end; cham(300, 300); dat(kho.viec:sub(1, 1) == "1", "không đánh dấu được"); phim("sau"); lai(); bam("Dọn việc xong"); local n = 0; for _ in kho.viec:gmatch("[^\n]+") do n = n + 1 end; dat(n == 8, "dọn sai"); print("Việc cần làm: thêm, đánh dấu, dọn đúng") end
print("DAT HET")
