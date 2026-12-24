-- ten: Xếp số 15
-- phu: Đẩy ô vào chỗ trống
-- hinh: luoi
-- nhom: tro choi
local o, buoc = {}, 0
local function cat() may.luu("o", table.concat(o, ",")); may.luu("buoc", buoc) end
local function trong() for i = 1, 16 do if o[i] == 0 then return i end end end
local function xong() for i = 1, 15 do if o[i] ~= i then return false end end; return true end
-- đẩy cả dãy giữa ô bấm và ô trống
local function day(i)
  local t = trong(); local d
  if (i - 1) // 4 == (t - 1) // 4 then d = i < t and -1 or 1 elseif (i - 1) % 4 == (t - 1) % 4 then d = i < t and -4 or 4 end
  if i == t or not d then return false end
  while t ~= i do o[t], o[t + d] = o[t + d], 0; t = t + d; buoc = buoc + 1 end
  return true
end
local function moi()
  for i = 1, 15 do o[i] = i end; o[16] = 0
  repeat for _ = 1, 300 do local t, k = trong(), ({-1, 1, -4, 4})[math.random(4)]; local i = t + k; if i >= 1 and i <= 16 then day(i) end end until not xong()
  buoc = 0; cat()
end
local function bam(i)
  if not day(i) then return end
  cat()
  if xong() then local nhat = may.doc("nhat", 0); if nhat == 0 or buoc < nhat then may.luu("nhat", buoc) end; may.hoi("Xếp xong rồi", "Hết " .. buoc .. " bước.", "Ván mới", moi) end
end
function vuot(h)
  local t = trong(); local x, y = (t - 1) % 4, (t - 1) // 4
  if h == "trai" and x < 3 then bam(t + 1) elseif h == "phai" and x > 0 then bam(t - 1) elseif h == "len" and y < 3 then bam(t + 4) elseif h == "xuong" and y > 0 then bam(t - 4) else return false end
  return true
end
function ve()
  local nhat = may.doc("nhat", 0)
  may.chu(40, 236, "Bước " .. buoc, {co = 44, dam = true, dong = 60}); if nhat > 0 then may.chu(344, 236, "Ít nhất " .. nhat, {co = 34, canh = "phai", rong = 300, dong = 60}) end
  may.o(34, 346, 616, 616, {bo = 32, vien = 3})
  for i = 1, 16 do
    local v, x, y = o[i], 46 + (i - 1) % 4 * 149, 358 + (i - 1) // 4 * 149
    if v > 0 then
      local dung = v == i
      may.o(x, y, 145, 145, {bo = 22, nen = dung and 0 or 255, vien = 3}); may.chu(x, y, v, {co = 72, dam = true, mau = dung and 255 or 0, canh = "giua", rong = 145, dong = 143})
      may.nut(x, y, 145, 145, function() bam(i) end)
    end
  end
  may.chu(0, 982, "Ô nền đen là đã đúng chỗ", {co = 30, canh = "giua", rong = may.rong, dong = 44})
  may.nut(40, 1060, 604, 112, function() may.hoi("Ván mới?", "Ván đang chơi sẽ bỏ.", "Ván mới", moi) end, {chu = "Ván mới"})
end
for v in may.doc("o", ""):gmatch("%d+") do o[#o + 1] = math.tointeger(tonumber(v)) end
buoc = may.doc("buoc", 0)
if #o ~= 16 then moi() end
