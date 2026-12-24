-- ten: Dò mìn
-- phu: Giữ ô để cắm cờ
-- hinh: min
-- nhom: tro choi
local W, H = 8, 10
local MUC = {{"Dễ", 9}, {"Vừa", 13}, {"Khó", 18}}
local min, mo, co, dau, het = {}, {}, {}, true, nil  -- het: "thua", "thang"
local cam, muc = false, may.doc("muc", 1)

local function ke(i)
  local r, x, y = {}, (i - 1) % W, (i - 1) // W
  for b = y - 1, y + 1 do for a = x - 1, x + 1 do if (a ~= x or b ~= y) and a >= 0 and b >= 0 and a < W and b < H then r[#r + 1] = b * W + a + 1 end end end
  return r
end
local function soQuanh(i) local n = 0; for _, j in ipairs(ke(i)) do n = n + min[j] end; return n end
local function cat() may.luu("min", table.concat(min)); may.luu("mo", table.concat(mo)); may.luu("co", table.concat(co)); may.luu("dau", dau); may.luu("het", het or ""); may.luu("muc", muc) end
local function moi(m) muc = m; for i = 1, W * H do min[i], mo[i], co[i] = 0, 0, 0 end; dau, het, cam = true, nil, false; cat() end
local function gai(tranh)  -- ô đầu tiên và quanh nó không bao giờ có mìn
  local cam_ = {[tranh] = true}; for _, j in ipairs(ke(tranh)) do cam_[j] = true end
  local n = 0
  while n < MUC[muc][2] do local i = math.random(W * H); if min[i] == 0 and not cam_[i] then min[i] = 1; n = n + 1 end end
end
local function moO(i)
  local d = {i}
  while #d > 0 do
    local k = table.remove(d)
    if mo[k] == 0 and co[k] == 0 then mo[k] = 1; if min[k] == 0 and soQuanh(k) == 0 then for _, j in ipairs(ke(k)) do if mo[j] == 0 then d[#d + 1] = j end end end end
  end
end
local function xet()
  local du = true
  for i = 1, W * H do if mo[i] == 1 and min[i] == 1 then het = "thua"; return end; if mo[i] == 0 and min[i] == 0 then du = false end end
  if du then het = "thang" end
end
local function camCo(i) if not het and mo[i] == 0 then co[i] = 1 - co[i]; cat() end end
local function bam(i)
  if het then return end
  if cam then camCo(i); return end
  if co[i] == 1 then may.bao("Ô này đang cắm cờ"); return end
  if dau then dau = false; gai(i) end
  if mo[i] == 1 then  -- bấm vào số đã đủ cờ thì mở các ô còn lại quanh nó
    local n = 0; for _, j in ipairs(ke(i)) do n = n + co[j] end
    if n == soQuanh(i) then for _, j in ipairs(ke(i)) do moO(j) end end
  else moO(i) end
  xet(); cat()
end
function ve()
  local C, X, Y, n = 76, 38, 270, 0
  for i = 1, W * H do n = n + co[i] end
  may.chu(0, 208, het == "thua" and "Trúng mìn rồi" or het == "thang" and "Sạch mìn, bạn thắng" or "Còn " .. (MUC[muc][2] - n) .. " quả mìn", {co = 38, dam = true, canh = "giua", rong = may.rong, dong = 52})
  for i = 1, W * H do
    local x, y = X + (i - 1) % W * C, Y + (i - 1) // W * C
    local lo = het and min[i] == 1
    if mo[i] == 1 or lo then
      may.o(x, y, C + 2, C + 2, {nen = lo and mo[i] == 1 and 0 or 255})
      if min[i] == 1 then may.hinh("min", x + 12, y + 12, 52, mo[i] == 1 and 255 or 0) else local s = soQuanh(i); if s > 0 then may.chu(x, y, s, {co = 46, dam = true, canh = "giua", rong = C, dong = C}) end end
    else
      may.o(x + 3, y + 3, C - 4, C - 4, {bo = 14, nen = 255, vien = 4})
      if co[i] == 1 then may.doan(x + 28, y + 18, x + 28, y + 60, 5); for k = 0, 13 do may.doan(x + 28, y + 18 + k, x + 54 - math.abs(k - 7) * 3, y + 18 + k, 2) end end
    end
    may.nut(x, y, C, C, function() bam(i) end, {giu = function() camCo(i) end})
  end
  may.nut(40, 1060, 294, 112, function() cam = not cam end, {chu = cam and "Đang cắm cờ" or "Cắm cờ", den = cam})
  may.nut(350, 1060, 294, 112, function() local t = {}; for i, m in ipairs(MUC) do t[i] = m[1] .. ", " .. m[2] .. " quả mìn" end; may.chon("Ván mới, chọn mức", t, function(i) moi(i) end, muc) end, {chu = "Ván mới"})
end
local function tach(s, t) for c in s:gmatch("%d") do t[#t + 1] = math.tointeger(tonumber(c)) end end
tach(may.doc("min", ""), min); tach(may.doc("mo", ""), mo); tach(may.doc("co", ""), co)
dau = may.doc("dau", true); het = may.doc("het", ""); if het == "" then het = nil end
if #min ~= W * H or #mo ~= W * H or #co ~= W * H then min, mo, co = {}, {}, {}; moi(1) end
