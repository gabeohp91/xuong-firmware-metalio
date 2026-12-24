-- ten: Việc cần làm
-- phu: Gạch khi xong
-- hinh: viec
local v, trang, N = {}, 1, 7  -- mỗi việc: {xong, chữ}
local function cat() local t = {}; for i, x in ipairs(v) do t[i] = (x[1] and "1" or "0") .. x[2] end; may.luu("viec", table.concat(t, "\n")) end
local function tong() return math.max(1, (#v + N - 1) // N) end
local function con() local n = 0; for _, x in ipairs(v) do if not x[1] then n = n + 1 end end; return n end
local function them() may.go("Việc cần làm", "", function(s) if s ~= "" then table.insert(v, 1, {false, (s:gsub("\n", " "))}); trang = 1; cat() end end) end
local function lat(d) local t = math.max(1, math.min(tong(), trang + d)); if t == trang then return false end; trang = t; return true end
function phim(p) return lat(p == "sau" and 1 or -1) end
function vuot(h) return lat((h == "trai" or h == "len") and 1 or -1) end
function ve()
  trang = math.min(trang, tong())
  may.chu(40, 206, #v == 0 and "" or con() == 0 and "Xong hết rồi" or "Còn " .. con() .. " việc", {co = 34, dam = true, dong = 50})
  if tong() > 1 then may.chu(344, 206, trang .. " / " .. tong(), {co = 34, canh = "phai", rong = 300, dong = 50}) end
  if #v == 0 then may.hinh("viec", 282, 420, 120); may.chu(0, 570, "Chưa có việc nào", {co = 44, dam = true, canh = "giua", rong = may.rong, dong = 60}); may.chunhieu(60, 640, "Bấm Thêm việc. Chạm vào việc để đánh dấu xong, giữ để sửa hoặc bỏ.", {co = 34, rong = 564, dong = 46, canh = "giua"}) end
  for k = 1, N do
    local i = (trang - 1) * N + k; local x = v[i]; if not x then break end
    local y = 264 + (k - 1) * 110
    may.o(40, y + 25, 56, 56, {bo = 16, vien = 4, nen = x[1] and 0 or 255}); if x[1] then may.doan(52, y + 54, 64, y + 66, 6, 255); may.doan(64, y + 66, 84, y + 40, 6, 255) end
    local w = may.chu(120, y, x[2], {co = 38, rong = 524, dong = 104}) or 0
    if x[1] then may.doan(120, y + 54, 120 + math.min(524, may.rongchu(x[2], {co = 38})), y + 54, 3) end
    may.doan(40, y + 107, 644, y + 107, 2, 120)
    may.nut(24, y, 636, 108, function() x[1] = not x[1]; cat() end, {giu = function()
      may.chon("Việc này", {"Sửa", "Đưa lên đầu", "Bỏ"}, function(c)
        if c == 1 then may.go("Sửa việc", x[2], function(s) if s ~= "" then x[2] = (s:gsub("\n", " ")); cat() end end)
        elseif c == 2 then table.remove(v, i); table.insert(v, 1, x); cat() else table.remove(v, i); cat() end
      end) end})
  end
  may.nut(40, 1060, 294, 112, function() local r = {}; for _, x in ipairs(v) do if not x[1] then r[#r + 1] = x end end; if #r == #v then may.bao("Chưa có việc nào xong") else v = r; cat() end end, {chu = "Dọn việc xong"})
  may.nut(350, 1060, 294, 112, them, {chu = "Thêm việc", den = true})
end
for d in may.doc("viec", ""):gmatch("[^\n]+") do v[#v + 1] = {d:sub(1, 1) == "1", d:sub(2)} end
