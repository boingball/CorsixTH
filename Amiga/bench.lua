-- Plays the real game without a display and reports the work in each tick.
local C = os.getenv("CTH") or "."
local GC = not os.getenv("NOGC")
local FRAMES = tonumber(os.getenv("FRAMES") or "5")
local TICKS = tonumber(os.getenv("TICKS") or "3000")
local EXTRA = tonumber(os.getenv("PATIENTS") or "0")
require "TH" do local f = io.open((os.getenv("HOSP") or "AMIGATEST:HOSP") .. "/DATA/MPALETTE.DAT", "rb"); local d = f:read("a") if d:sub(1, 3) == "RNC" then d = assert(require("rnc").decompress(d)) end shim_palette(d); f:close() end
assert(loadfile("CorsixTH.lua"))(...)
local app = TheApp
local kb = (collectgarbage("count") // 1 | 0)
print(("menu: %d KB of Lua"):format(kb))
math.randomseed(1234)
assert(app:loadLevel(1, "full", "Bench"), "level did not load")
local world, ui = app.world, app.ui
local hosp = ui.hospital
local map = app.map.th
local mw, mh = map:size()
hosp.balance = 1000000
print(("level: %d KB of Lua, map %dx%d"):format((collectgarbage("count") // 1 | 0), mw, mh))
for _, w in ipairs(ui.windows) do if w.class ~= _G.UIBottomPanel then end end
world.user_actions_allowed = true

local function floor(x, y)
  if x < 1 or y < 1 or x > mw or y > mh then return false end
  local f = map:getCellFlags(x, y)
  return f.hospital and f.buildable and f.passable and not f.room and f.owner == hosp:getPlayerIndex()
end
local function build(id, w, h)
  local info
  for _, r in ipairs(world.available_rooms) do if r.id == id then info = r end end
  if not info then print("no room " .. id) return end
  for y = 2, mh - h - 1 do for x = 2, mw - w - 1 do
    local ok = true
    for j = -1, h do for i = -1, w do if not floor(x + i, y + j) then ok = false break end end if not ok then break end end
    if ok then
      local e = UIEditRoom(ui, info)
      ui:addWindow(e)
      e:setBlueprintRect(x, y, w, h)
      e:confirm(true)
      if e.phase == "door" then
        local found
        for _, side in ipairs{"south", "east", "north", "west"} do
          for i = 1, (side == "south" or side == "north") and w - 2 or h - 2 do
            local dx = side == "west" and x or side == "east" and x + w - 1 or x + i
            local dy = side == "north" and y or side == "south" and y + h - 1 or y + i
            e:setDoorBlueprint(dx, dy, side)
            if e.blueprint_door.valid then found = true break end
          end
          if found then break end
        end
        if found then
          e:confirm(true); e:confirm(true)
          if e.phase == "objects" then
            local tries = 0
            while #e.objects > 0 and tries < 60 do
              tries = tries + 1
              local placed
              e:setActiveIndex(1)
              for _, o in ipairs{"north", "east", "south", "west"} do
                if e.objects[1].object.orientations[o] then
                  e:setOrientation(o)
                  for cy = y, y + h - 1 do for cx = x, x + w - 1 do
                    e:setBlueprintCell(cx, cy)
                    if e.object_blueprint_good then e:placeObject(true) placed = true break end
                  end if placed then break end end
                end
                if placed then break end
              end
              if not placed then print("  could not place " .. e.objects[1].object.id .. " in " .. id) break end
            end
            if #e.objects == 0 then e:confirm(true) print("built " .. id .. " at " .. x .. "," .. y) return true end
          end
        end
      end
      if not e.closed then e:abortRoom() end
      pcall(function() ui:removeWindow(e) end)
    end
  end end
  print("no place for " .. id)
end
local function put(id)
  for y = 2, mh - 5 do for x = 2, mw - 5 do
    local ok = true
    for j = -2, 3 do for i = -2, 3 do if not floor(x + i, y + j) then ok = false end end end
    if ok then
      local o = world:newObject(id, x, y, "north")
      world:objectPlaced(o)
      print("put " .. id .. " at " .. x .. "," .. y)
      return o, x, y
    end
  end end
end
local _, rx, ry = put("reception_desk")
build("gp", 4, 4) build("gp", 4, 4) build("general_diag", 5, 5) build("pharmacy", 4, 4) build("ward", 6, 6)
build("psych", 5, 5) build("staff_room", 4, 4) build("toilets", 4, 4) build("gp", 4, 4)
local function hire(class, attr)
  local StaffProfile = _G["StaffProfile"]
  local p = StaffProfile(world, class, _S.staff_class[class:lower()] or class)
  p:randomise(1)
  if attr then p.is_psychiatrist = attr end
  local s = world:newEntity(p.humanoid_class, 2, 2)
  s:setProfile(p) s:setTile(rx, ry + 2) hosp:addStaff(s) s:setHospital(hosp) s:onPlaceInCorridor()
end
for i = 1, 6 do hire("Doctor", i > 4 and 1 or nil) end
for _ = 1, 4 do hire("Nurse") end
for _ = 1, 2 do hire("Receptionist") end
for _ = 1, 3 do hire("Handyman") end
for w = #ui.windows, 1, -1 do local d = ui.windows[w] if d.modal_class or class.is(d, UIWatch) then pcall(d.close, d) end end
hosp:open()
world:setSpeed("Normal")
print(("hospital: %d KB of Lua, %d rooms, tick_rate %d hours %d"):format((collectgarbage("count") // 1 | 0), #world.rooms, world.tick_rate, world.hours_per_tick))

local stat = _G.shim_stats or function() return 0, 0, 0 end
local function measure(label, n, f)
  collectgarbage("collect")
  local t0, worst = os.clock(), 0
  local d0, p0 = stat()
  for i = 1, n do
    local a = os.clock()
    f(i)
    if GC then collectgarbage("step", 2) end
    a = os.clock() - a
    if a > worst then worst = a end
  end
  local t = os.clock() - t0
  local d1, p1 = stat()
  print(("%-22s %6d x %7.1f us  worst %7.1f us  %6.1f draws %8.0f pixels  %d KB"):format(label, n, t / n * 1e6, worst * 1e6, (d1 - d0) / n, (p1 - p0) / n, (collectgarbage("count") // 1 | 0)))
end
local function counts()
  local pat = 0
  for _, e in ipairs(world.entities) do if class.is(e, Patient) then pat = pat + 1 end end
  return pat, #world.entities
end
local function tidy() for w = #ui.windows, 1, -1 do local d = ui.windows[w] if class.is(d, UIInformation) or class.is(d, UIWatch) then d:close() end end end
tidy()
do local sx, sy = app.map:WorldToScreen(63, 58) ui:scrollMapTo(sx, sy) end
for step = 1, 1 do
  for i = 1, EXTRA do world:spawnPatient(hosp) end
  measure("tick", TICKS, function()
    if world:isPaused() then world:setSpeed("Normal") end
    app:onTick() tidy()
  end)
  print(("   %d patients, %d things, day %s, cash %d, rep %d, paused %s"):format((counts()), select(2, counts()), world.game_date:tostring(), hosp.balance // 1 | 0, hosp.reputation // 1 | 0, tostring(world:isPaused())))
  measure("frame", FRAMES, function() app:drawFrame() end)
end
do local h = 0 for y = 1, mh do for x = 1, mw do h = (h * 31 + (map:getCellTemperature(x, y) * 1000000 // 1 | 0)) % 1000000007 end end print("heat sum", h) end
tidy() app:drawFrame() print("shot", shim_shot((os.getenv("SHOT") or "AMIGATEST:out/shot") .. ".ppm"))
for w = 1, #ui.windows do local d = ui.windows[w] print("window", d.modal_class, class.type and class.type(d)) end
os.exit(0)
