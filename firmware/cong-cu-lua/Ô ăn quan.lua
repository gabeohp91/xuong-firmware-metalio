-- ten: Ô ăn quan
-- phu: Trò chơi dân gian
-- hinh: quan
-- nhom: tro choi
-- 12 ô chạy vòng: 1 và 7 là ô quan; 2..6 hàng máy (trái sang phải), 8..12 hàng người (phải sang trái).
-- Mỗi quan tính 10 dân. d[i]: số dân, q[i]: còn quan hay không.
local d, q, an, chon, tin, doi = {}, {}, {0, 0}, nil, "", {}  -- an[1]: người, an[2]: máy
local NG, MA = {12, 11, 10, 9, 8}, {2, 3, 4, 5, 6}

local function cat() may.luu("d", table.concat(d, ",")); may.luu("q", (q[1] and "1" or "0") .. (q[7] and "1" or "0")); may.luu("an", an[1] .. "," .. an[2]); may.luu("tin", tin) end
local function gia(b, i) return b.d[i] + (b.q[i] and 10 or 0) end
local function ke(i, h) return (i - 1 + h) % 12 + 1 end
-- rải từ ô i theo hướng h trên bàn b, trả về số ăn được
local function rai(b, i, h)
  local duoc, tay = 0, b.d[i]; b.d[i] = 0
  for _ = 1, 400 do
    while tay > 0 do i = ke(i, h); b.d[i] = b.d[i] + 1; tay = tay - 1 end
    local n = ke(i, h)
    if n == 1 or n == 7 then
      if gia(b, n) > 0 then return duoc end          -- tới ô quan còn quân thì mất lượt
    elseif b.d[n] > 0 then tay = b.d[n]; b.d[n] = 0; i = n; goto tiep end
    while gia(b, n) == 0 do                          -- một ô trống rồi tới ô có quân thì ăn, có thể ăn tiếp
      local m = ke(n, h)
      if gia(b, m) == 0 then return duoc end
      duoc = duoc + gia(b, m); b.d[m] = 0; b.q[m] = false; n = ke(m, h)
    end
    do return duoc end
    ::tiep::
  end
  return duoc
end
local function chep(b) return {d = {table.unpack(b.d)}, q = {[1] = b.q[1], [7] = b.q[7]}} end
local function hetVan() return gia({d = d, q = q}, 1) == 0 and gia({d = d, q = q}, 7) == 0 end
local function tong(ds) local t = 0; for _, i in ipairs(ds) do t = t + d[i] end; return t end
local function gieo(ai, ds)  -- hết dân trong hàng thì bỏ ra năm dân, mỗi ô một
  if tong(ds) > 0 then return false end
  for _, i in ipairs(ds) do d[i] = 1 end; an[ai] = an[ai] - 5; return true
end
local function moi() for i = 1, 12 do d[i] = 5 end; d[1], d[7] = 0, 0; q = {[1] = true, [7] = true}; an = {0, 0}; chon, tin, doi = nil, "Bạn đi trước: chọn một ô ở hàng dưới", {}; cat() end
local function ketThuc()
  if not hetVan() then return false end
  an[1] = an[1] + tong(NG); an[2] = an[2] + tong(MA); for i = 1, 12 do d[i] = 0 end
  tin = "Hết quan, tàn dân. " .. (an[1] > an[2] and "Bạn thắng" or an[1] < an[2] and "Máy thắng" or "Hoà"); return true
end
local function mayDi()
  local them = gieo(2, MA) and "Máy gieo lại 5 dân. " or ""
  local tot, diem
  for _, i in ipairs(MA) do if d[i] > 0 then for _, h in ipairs({1, -1}) do
    local b = chep({d = d, q = q}); local s = rai(b, i, h); local xau = 0
    for _, j in ipairs(NG) do if b.d[j] > 0 then for _, k in ipairs({1, -1}) do xau = math.max(xau, rai(chep(b), j, k)) end end end
    s = s - xau * 0.8 + math.random() * 0.5
    if not diem or s > diem then tot, diem = {i, h}, s end
  end end end
  local b = {d = d, q = q}; local s = rai(b, tot[1], tot[2]); an[2] = an[2] + s
  tin = them .. "Máy rải ô thứ " .. (tot[1] - 1) .. " sang " .. (tot[2] == 1 and "phải" or "trái") .. (s > 0 and ", ăn " .. s or ", không ăn được")
end
local function di(h)
  local i = chon; chon = nil; if not i or d[i] == 0 then return end
  local cu = {table.unpack(d)}
  local s = rai({d = d, q = q}, i, h); an[1] = an[1] + s
  local minh = s > 0 and "Bạn ăn " .. s .. ". " or ""
  if not ketThuc() then mayDi(); tin = minh .. tin; if not ketThuc() and gieo(1, NG) then tin = tin .. ". Bạn gieo lại 5 dân" end end
  doi = {}; for k = 1, 12 do doi[k] = cu[k] ~= d[k] end
  cat()
end
local function quan(x, y, w, h, n)  -- vẽ dân thành chấm, nhiều quá thì chỉ ghi số
  local c = w > 90 and 4 or 3
  for k = 0, math.min(n, c * 4) - 1 do may.tron(x + w / 2 + (k % c - (c - 1) / 2) * 23, y + 34 + (k // c) * 23, 8, {nen = 0}) end
  may.chu(x, y + h - 58, n, {co = 38, dam = true, canh = "giua", rong = w, dong = 50})
end
function ve()
  may.chu(40, 208, "Máy ăn được", {co = 34, dong = 60}); may.chu(344, 208, an[2], {co = 56, dam = true, canh = "phai", rong = 300, dong = 60})
  local Y, C, HO = 296, 84, 190
  may.o(40, Y, 604, HO * 2, {bo = 90, vien = 5})
  for _, i in ipairs({1, 7}) do
    local x = i == 1 and 40 or 40 + 92 + 5 * C
    if q[i] then may.tron(x + 46, Y + 120, 30, {nen = 0}) end
    may.chu(x, Y + 170, d[i] + (q[i] and 10 or 0), {co = 40, dam = true, canh = "giua", rong = 92, dong = 54})
    if d[i] > 0 then may.chu(x, Y + 224, d[i] .. " dân", {co = 30, canh = "giua", rong = 92, dong = 40}) end
  end
  for k = 0, 4 do
    local x = 132 + k * C
    may.o(x, Y, C + 3, HO, {vien = 3}); quan(x, Y, C, HO, d[MA[k + 1]])
    local i = NG[k + 1]; may.o(x, Y + HO, C + 3, HO, {vien = chon == i and 10 or 3, nen = 255}); quan(x, Y + HO, C, HO, d[i])
    may.nut(x, Y + HO, C, HO, function() if hetVan() then return end; if d[i] == 0 then may.bao("Ô này trống") else chon = chon ~= i and i or nil end end)
  end
  may.chu(40, 690, "Bạn ăn được", {co = 34, dong = 60}); may.chu(344, 690, an[1], {co = 56, dam = true, canh = "phai", rong = 300, dong = 60})
  may.chunhieu(40, 774, tin, {co = 34, rong = 604, dong = 46, toida = 3})
  if chon then  -- hàng người: sang trái trên màn là chạy theo chiều tăng số ô
    may.nut(40, 924, 294, 112, function() di(1) end, {chu = "Rải sang trái", den = true}); may.nut(350, 924, 294, 112, function() di(-1) end, {chu = "Rải sang phải", den = true})
  end
  may.nut(40, 1060, 294, 112, function() may.hoi("Luật chơi", "Bốc hết dân trong một ô, rải mỗi ô một quân. Hết quân mà ô kế còn dân thì bốc rải tiếp. Gặp một ô trống rồi tới ô có quân thì ăn ô đó. Quan tính 10. Hết hai quan là xong ván.", "Đã hiểu", function() end) end, {chu = "Luật chơi"})
  may.nut(350, 1060, 294, 112, function() moi() end, {chu = "Ván mới"})
end
function phim(p)  -- phím Trước, Sau: chọn ô, khỏi phải chạm
  if hetVan() then return end
  local x = 0; for k, i in ipairs(NG) do if i == chon then x = k end end
  for _ = 1, 5 do x = p == "sau" and x % 5 + 1 or (x - 2) % 5 + 1; if d[NG[x]] > 0 then chon = NG[x]; return true end end
end
for v in may.doc("d", ""):gmatch("%d+") do d[#d + 1] = math.tointeger(tonumber(v)) end
local a, b = may.doc("an", ""):match("^(%-?%d+),(%-?%d+)$")
if #d == 12 and a then local s = may.doc("q", "11"); q = {[1] = s:sub(1, 1) == "1", [7] = s:sub(2, 2) == "1"}; an = {math.tointeger(tonumber(a)), math.tointeger(tonumber(b))}; tin = may.doc("tin", "") else d = {}; moi() end
