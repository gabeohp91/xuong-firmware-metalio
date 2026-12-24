-- ten: Sudoku
-- phu: Ba mức khó
-- hinh: lich
-- nhom: tro choi
-- Đề được đào ngược: chỉ bỏ một số khi nhìn các số còn lại suy ra được ngay, nên đề nào cũng có đúng một lời giải và không phải đoán mò.
local MUC = {{"Dễ", 36}, {"Vừa", 45}, {"Khó", 56}}
local giai, de, dien, nhap = {}, {}, {}, {}
local chon, cheDoNhap, muc = 41, false, may.doc("muc", 1)

local function xao(t) for i = #t, 2, -1 do local j = math.random(i); t[i], t[j] = t[j], t[i] end; return t end
local function thuTu()  -- chín hàng, xáo trong từng khối và xáo khối
  local r = {}
  for _, k in ipairs(xao({0, 1, 2})) do for _, h in ipairs(xao({0, 1, 2})) do r[#r + 1] = k * 3 + h end end
  return r
end
local function cungNhom(a, b)
  local ha, ca, hb, cb = (a - 1) // 9, (a - 1) % 9, (b - 1) // 9, (b - 1) % 9
  return ha == hb or ca == cb or (ha // 3 == hb // 3 and ca // 3 == cb // 3)
end
local BAN = {}  -- 20 ô cùng hàng, cột, khối của từng ô
for i = 1, 81 do BAN[i] = {}; for j = 1, 81 do if i ~= j and cungNhom(i, j) then table.insert(BAN[i], j) end end end
local function datDuoc(t, i, v) for _, j in ipairs(BAN[i]) do if t[j] == v then return false end end; return true end
local function suyRa(t, i, v)  -- ô i trống: có suy ra được v không
  local n = 0
  for k = 1, 9 do if datDuoc(t, i, k) then n = n + 1 end end
  if n == 1 then return true end
  local h, c = (i - 1) // 9, (i - 1) % 9
  local function rieng(ds) for _, j in ipairs(ds) do if j ~= i and t[j] == 0 and datDuoc(t, j, v) then return false end end; return true end
  local a, b, k = {}, {}, {}
  for x = 0, 8 do a[x + 1] = h * 9 + x + 1; b[x + 1] = x * 9 + c + 1; k[x + 1] = (h // 3 * 3 + x // 3) * 9 + c // 3 * 3 + x % 3 + 1 end
  return rieng(a) or rieng(b) or rieng(k)
end
local function cat()
  may.luu("giai", table.concat(giai)); may.luu("de", table.concat(de)); may.luu("dien", table.concat(dien)); may.luu("nhap", table.concat(nhap, ",")); may.luu("muc", muc)
end
local function taoDe(m)
  local so, h, c = xao({1, 2, 3, 4, 5, 6, 7, 8, 9}), thuTu(), thuTu()
  for y = 0, 8 do for x = 0, 8 do giai[y * 9 + x + 1] = so[(h[y + 1] * 3 + h[y + 1] // 3 + c[x + 1]) % 9 + 1] end end
  for i = 1, 81 do de[i] = giai[i]; nhap[i] = 0 end
  local vt, bo = {}, 0
  for i = 1, 81 do vt[i] = i end
  for _, i in ipairs(xao(vt)) do
    if bo >= MUC[m][2] then break end
    local v = de[i]; de[i] = 0
    if suyRa(de, i, v) then bo = bo + 1 else de[i] = v end
  end
  return bo
end
local function moi(m)
  muc = m
  for _ = 1, 6 do if taoDe(m) >= math.min(48, MUC[m][2]) then break end end  -- đề khó phải trống ít nhất 48 ô
  for i = 1, 81 do dien[i] = 0 end
  chon = 41; cheDoNhap = false; cat()
end
local function so(i) return de[i] > 0 and de[i] or dien[i] end
local function xong() for i = 1, 81 do if so(i) ~= giai[i] then return false end end; return true end
local function danh(v)
  if de[chon] > 0 then may.bao("Ô này là số của đề"); return end
  if v == 0 then dien[chon], nhap[chon] = 0, 0
  elseif cheDoNhap then dien[chon] = 0; nhap[chon] = nhap[chon] ~ (1 << v)
  else dien[chon] = dien[chon] == v and 0 or v; nhap[chon] = 0 end
  cat()
  if xong() then may.hoi("Giải xong rồi", "Mức " .. MUC[muc][1]:lower() .. ". Chơi tiếp ván khác?", "Ván mới", function() moi(muc) end) end
end
function phim(p)  -- phím Trước, Sau: nhảy tới ô trống kế tiếp
  local d = p == "sau" and 1 or -1
  for k = 1, 81 do local i = (chon - 1 + d * k) % 81 + 1; if so(i) == 0 then chon = i; return true end end
end
function ve()
  local C, X, Y = 67, 40, 206
  for i = 1, 81 do
    local x, y, v = X + (i - 1) % 9 * C, Y + (i - 1) // 9 * C, so(i)
    local nen, trung = i == chon and 0 or 255, i ~= chon and so(chon) > 0 and v == so(chon)
    local mau = nen == 0 and 255 or 0
    may.o(x, y, C, C, {nen = nen}); if trung then may.o(x + 6, y + 6, C - 11, C - 11, {vien = 5, bo = 14}) end
    if v > 0 then
      may.chu(x, y, v, {co = 44, dam = de[i] > 0, mau = mau, canh = "giua", rong = C, dong = C - 2})
      if de[i] == 0 then for _, j in ipairs(BAN[i]) do if so(j) == v then may.doan(x + 10, y + C - 9, x + C - 10, y + C - 9, 4, mau); break end end end
    elseif nhap[i] > 0 then
      for k = 1, 9 do if nhap[i] & (1 << k) ~= 0 then may.chu(x + (k - 1) % 3 * 22, y + (k - 1) // 3 * 21, k, {co = 20, mau = mau, canh = "giua", rong = 22, dong = 22}) end end
    end
    may.nut(x, y, C, C, function() chon = i end)
  end
  for k = 0, 9 do
    local d = k % 3 == 0 and 5 or 2
    may.doan(X, Y + k * C, X + 9 * C, Y + k * C, d, k % 3 == 0 and 0 or 110); may.doan(X + k * C, Y, X + k * C, Y + 9 * C, d, k % 3 == 0 and 0 or 110)
  end
  for k = 1, 10 do
    local x, y = 40 + (k - 1) % 5 * 122, 832 + (k - 1) // 5 * 118
    may.nut(x, y, 114, 108, function() danh(k % 10) end, k < 10 and {chu = tostring(k), co = 50} or {chu = "Xoá"})
  end
  may.nut(40, 1080, 294, 108, function() cheDoNhap = not cheDoNhap end, {chu = cheDoNhap and "Đang ghi nháp" or "Ghi nháp", den = cheDoNhap})
  may.nut(350, 1080, 294, 108, function() local t = {}; for i, m in ipairs(MUC) do t[i] = m[1] end; may.chon("Ván mới, chọn mức", t, function(i) moi(i) end, muc) end, {chu = "Ván mới"})
end
local function tach(s, t) for c in s:gmatch("%d") do t[#t + 1] = math.tointeger(tonumber(c)) end end
tach(may.doc("giai", ""), giai); tach(may.doc("de", ""), de); tach(may.doc("dien", ""), dien)
for v in may.doc("nhap", ""):gmatch("%d+") do nhap[#nhap + 1] = math.tointeger(tonumber(v)) end
if #giai ~= 81 or #de ~= 81 or #dien ~= 81 or #nhap ~= 81 then giai, de, dien, nhap = {}, {}, {}, {}; moi(1) end
