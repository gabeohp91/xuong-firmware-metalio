-- ten: 2048
-- phu: Vuốt để dồn số
-- hinh: luoi
-- nhom: tro choi
local o, diem, nhat, truoc, truocDiem = {}, 0, may.doc("nhat", 0), nil, 0

local function cat()
  may.luu("ban", table.concat(o, ",")); may.luu("diem", diem)
  if diem > nhat then nhat = diem; may.luu("nhat", nhat) end
end
local function them()
  local t = {}
  for i = 1, 16 do if o[i] == 0 then t[#t + 1] = i end end
  if #t > 0 then o[t[math.random(#t)]] = math.random(10) == 1 and 4 or 2 end
end
local function moi()
  for i = 1, 16 do o[i] = 0 end
  diem, truoc = 0, nil; them(); them(); cat()
end
local function het()
  for i = 1, 16 do
    if o[i] == 0 then return false end
    if i % 4 ~= 0 and o[i] == o[i + 1] then return false end
    if i <= 12 and o[i] == o[i + 4] then return false end
  end
  return true
end
-- dồn một hàng bốn ô, trả về hàng mới và điểm được cộng
local function don(h)
  local r, d, cong = {}, 0, false
  for _, v in ipairs(h) do
    if v > 0 then
      if cong and r[#r] == v then r[#r] = v * 2; d = d + v * 2; cong = false
      else r[#r + 1] = v; cong = true end
    end
  end
  while #r < 4 do r[#r + 1] = 0 end
  return r, d
end
function vuot(huong)
  local cu, cong, doi = {table.unpack(o)}, 0, false
  for k = 0, 3 do
    local vt = {}
    for i = 0, 3 do
      if huong == "trai" then vt[i + 1] = k * 4 + i + 1
      elseif huong == "phai" then vt[i + 1] = k * 4 + 4 - i
      elseif huong == "len" then vt[i + 1] = i * 4 + k + 1
      else vt[i + 1] = (3 - i) * 4 + k + 1 end
    end
    local h = {}
    for i = 1, 4 do h[i] = o[vt[i]] end
    local r, d = don(h)
    cong = cong + d
    for i = 1, 4 do if o[vt[i]] ~= r[i] then doi = true end; o[vt[i]] = r[i] end
  end
  if not doi then return false end
  truoc, truocDiem = cu, diem; diem = diem + cong; them(); cat()
  if het() then may.hoi("Hết nước đi", "Được " .. diem .. " điểm. Cao nhất " .. nhat .. ".", "Ván mới", function() moi() end) end
  return true
end
function ve()
  may.chu(40, 212, "Điểm", {co = 30, dong = 40}); may.chu(40, 250, diem, {co = 56, dam = true, dong = 70})
  may.chu(344, 212, "Cao nhất", {co = 30, canh = "phai", rong = 300, dong = 40}); may.chu(344, 250, nhat, {co = 56, dam = true, canh = "phai", rong = 300, dong = 70})
  may.o(34, 346, 616, 616, {bo = 32, vien = 3})
  for i = 0, 15 do
    local v, x, y = o[i + 1], 46 + (i % 4) * 149, 358 + (i // 4) * 149
    local den = v >= 128
    -- chỉ đen và trắng để màn quét một lượt là xong: số càng lớn viền càng dày, từ 128 thì ô đen
    may.o(x, y, 145, 145, {bo = 22, nen = den and 0 or 255, vien = v > 0 and not den and (v >= 32 and 14 or v >= 8 and 8 or 3) or 0})
    if v == 0 then may.o(x + 66, y + 66, 13, 13, {bo = 6, nen = 0})
    else may.chu(x, y, v, {co = v < 100 and 72 or v < 1000 and 60 or 46, dam = true, mau = den and 255 or 0, canh = "giua", rong = 145, dong = 143}) end
  end
  may.chu(0, 982, "Vuốt theo bốn hướng, hai ô giống nhau thì gộp lại", {co = 30, canh = "giua", rong = may.rong, dong = 44})
  may.nut(40, 1060, 294, 112, function() if truoc then o, diem, truoc = truoc, truocDiem, nil; cat() else may.bao("Chỉ lùi được một nước") end end, {chu = "Lùi một nước"})
  may.nut(350, 1060, 294, 112, function() may.hoi("Ván mới?", "Ván đang chơi sẽ bỏ.", "Ván mới", function() moi() end) end, {chu = "Ván mới", den = true})
end
local s = may.doc("ban", "")
for v in s:gmatch("%d+") do o[#o + 1] = math.tointeger(tonumber(v)) end
diem = may.doc("diem", 0)
if #o ~= 16 then moi() end
