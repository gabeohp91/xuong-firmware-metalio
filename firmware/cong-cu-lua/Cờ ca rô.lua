-- ten: Cờ ca rô
-- phu: Với máy, hai người
-- hinh: caro
-- nhom: tro choi
-- Bàn 10 x 12, năm quân liền là thắng. 1 là X đi trước, 2 là O.
local W, H = 10, 12
local o, nuoc, hai, thang = {}, {}, may.doc("hai", false), nil
local HUONG = {{1, 0}, {0, 1}, {1, 1}, {1, -1}}

local function tai(x, y) if x < 0 or y < 0 or x >= W or y >= H then return 3 end; return o[y * W + x + 1] end
local function cat() may.luu("nuoc", table.concat(nuoc, ",")); may.luu("hai", hai) end
local function dem(x, y, dx, dy, q) local n = 0; while tai(x + dx, y + dy) == q do n = n + 1; x, y = x + dx, y + dy end; return n, tai(x + dx, y + dy) == 0 end
local function xetThang(i)
  local x, y, q = (i - 1) % W, (i - 1) // W, o[i]
  for _, h in ipairs(HUONG) do
    local a, b = dem(x, y, h[1], h[2], q), dem(x, y, -h[1], -h[2], q)
    if a + b >= 4 then return {x - b * h[1], y - b * h[2], x + a * h[1], y + a * h[2]} end
  end
end
-- điểm của ô (x, y) nếu quân q đặt vào: dài và còn hở thì cao
local DIEM = {[0] = {0, 1, 3}, {0, 6, 20}, {0, 40, 220}, {0, 500, 6000}, {200000, 200000, 200000}}
local function tinh(x, y, q)
  local t = 0
  for _, h in ipairs(HUONG) do
    local a, ha = dem(x, y, h[1], h[2], q); local b, hb = dem(x, y, -h[1], -h[2], q)
    t = t + DIEM[math.min(4, a + b)][(ha and 1 or 0) + (hb and 1 or 0) + 1]
  end
  return t
end
local function dat(i)
  local q = #nuoc % 2 + 1; o[i] = q; nuoc[#nuoc + 1] = i; thang = xetThang(i)
end
local function mayDi()
  local tot, diem = nil, -1
  for i = 1, W * H do
    if o[i] == 0 then
      local x, y = (i - 1) % W, (i - 1) // W; local q = #nuoc % 2 + 1
      local d = tinh(x, y, q) * 1.1 + tinh(x, y, 3 - q) + (10 - math.abs(x - 4.5) - math.abs(y - 5.5)) * 0.1 + math.random()
      if d > diem then tot, diem = i, d end
    end
  end
  if tot then dat(tot) end
end
local function moi() for i = 1, W * H do o[i] = 0 end; nuoc, thang = {}, nil; cat() end
local function di(i)
  if thang or o[i] ~= 0 then return end
  dat(i)
  if not hai and not thang and #nuoc < W * H then mayDi() end
  cat()
end
local function luiLai()
  if #nuoc == 0 then return end
  for _ = 1, hai and 1 or (#nuoc % 2 == 0 and 2 or 1) do local i = table.remove(nuoc); if i then o[i] = 0 end end
  thang = nil; cat()
end
function ve()
  local C, X, Y = 62, 32, 270
  local s
  if thang then local q = o[nuoc[#nuoc]]; s = hai and ((q == 1 and "X" or "O") .. " thắng") or (q == 1 and "Bạn thắng" or "Máy thắng")
  elseif #nuoc == W * H then s = "Hoà"
  elseif hai then s = "Tới lượt " .. (#nuoc % 2 == 0 and "X" or "O") else s = "Bạn là X, tới lượt bạn" end
  may.chu(0, 208, s, {co = 38, dam = true, canh = "giua", rong = may.rong, dong = 52})
  for k = 0, H do may.doan(X, Y + k * C, X + W * C, Y + k * C, 2, 90) end
  for k = 0, W do may.doan(X + k * C, Y, X + k * C, Y + H * C, 2, 90) end
  for i = 1, W * H do
    local x, y = X + (i - 1) % W * C, Y + (i - 1) // W * C
    if i == nuoc[#nuoc] then may.o(x + 1, y + 1, C - 1, C - 1, {nen = 255, vien = 5}) end
    if o[i] == 1 then may.doan(x + 15, y + 15, x + C - 15, y + C - 15, 8); may.doan(x + C - 15, y + 15, x + 15, y + C - 15, 8)
    elseif o[i] == 2 then may.tron(x + C / 2, y + C / 2, 18, {vien = 6}) end
    may.nut(x, y, C, C, function() di(i) end)
  end
  if thang then local f = function(a, b) return X + a * C + C / 2, Y + b * C + C / 2 end; local a, b = f(thang[1], thang[2]); local c, d = f(thang[3], thang[4]); may.doan(a, b, c, d, 12) end
  may.nut(32, 1060, 196, 112, luiLai, {chu = "Đi lại"})
  may.nut(244, 1060, 196, 112, function() hai = not hai; moi() end, {chu = hai and "Hai người" or "Với máy"})
  may.nut(456, 1060, 196, 112, moi, {chu = "Ván mới", den = true})
end
moi_ = may.doc("nuoc", "")
for i = 1, W * H do o[i] = 0 end
for v in moi_:gmatch("%d+") do local i = math.tointeger(tonumber(v)); if o[i] == 0 then dat(i) end end
