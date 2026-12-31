-- a session to take the counts from: film, menu, building, the pointer, scrolling, music, saving and loading
local app, SDL = TheApp, require("sdl")
local TICKS, EXTRA, GC, FRAMES, C = 100, 0, true, 1, "."
local real, began, stage, n = app.eventHandlers.timer, SDL.getTicks(), "film", 0
local function sequence()
assert(app:loadLevel(1, "full", "Bench"), "level did not load")
local world, ui = app.world, app.ui
local hosp = ui.hospital
local map = app.map.th
local mw, mh = map:size()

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

io.stdout:setvbuf("no")
local seed = tonumber(os.getenv("SEED") or "1") math.randomseed(seed)
local function settle(n, f) for i = 1, n do for _ = 1, 3 do app:onTick() end if f then f(i) end app:drawFrame() collectgarbage("step", 2) end end
local cx, cy = 320, 240
local function move(x, y) local dx, dy = x - cx, y - cy cx, cy = x, y ui:onMouseMove(x, y, dx, dy) ui.cursor_x, ui.cursor_y = x, y end
local function sweep(x0, y0, x1, y1, n) settle(n, function(i) move(x0 + (x1 - x0) * i // n, y0 + (y1 - y0) * i // n) end) end
print("windows", #ui.windows)
settle(20)
local _, rx, ry = put("reception_desk")
settle(20)
build("gp", 4, 4)
sweep(320, 200, 320, 479, 20)
local function hire(class, psy)
  local p = StaffProfile(world, class, _S.staff_class[class:lower()] or class)
  p:randomise(1) if psy then p.is_psychiatrist = psy end
  local s = world:newEntity(p.humanoid_class, 2, 2)
  s:setProfile(p) s:setTile(rx, ry + 2) hosp:addStaff(s) s:setHospital(hosp) s:onPlaceInCorridor()
end
hire("Doctor") hire("Receptionist")
settle(60)
for round = 1, tonumber("2") do
  print("round", round)
  build("psych", 5, 5)
  sweep(500, 100, 560, 479, 12)     -- from the tick to the very bottom
  settle(40)                         -- and scroll there
  sweep(560, 479, 100, 470, 20) sweep(100, 470, 639, 0, 20) settle(20) sweep(639, 0, 320, 479, 20)
  settle(60)
end
print("tutorial", tostring(ui.tutorial and ui.tutorial.chapter), "windows", #ui.windows)
settle(150)
print("SEQUENCE FINISHED", world.game_date:tostring())

end
app.eventHandlers.timer = function(...)
  local t = SDL.getTicks() - began n = n + 1
  if stage == "film" and (t > 150000 or (n > 400 and not app.moviePlayer.playing)) then
    print("DRIVE film over", t, n, app.moviePlayer.playing) if app.moviePlayer.playing then app.moviePlayer:stop() end stage, began, n = "menu", SDL.getTicks(), 0
  elseif stage == "menu" and t > 25000 then
    print("DRIVE menu over", n) sequence() print("DRIVE live") stage, began, n = "live", SDL.getTicks(), 0
  elseif stage == "live" then
    local ui = app.ui
    if n % 40 < 20 then ui:scrollMap(n % 80 < 40 and 12 or -12, n % 160 < 80 and 6 or -6) end
    if n % 100 == 50 then pcall(ui.playSound, ui, "selectx.wav") end
    if t > 150000 then
      print("DRIVE save") assert(pcall(app.save, app, "PROGDIR:Config/Saves/train.sav")) print("DRIVE load") print(pcall(app.load, app, "PROGDIR:Config/Saves/train.sav"))
      stage, began, n = "after", SDL.getTicks(), 0
    end
  elseif stage == "after" and t > 20000 then print("DRIVE finished") os.exit(0) end
  return real(...)
end
print("DRIVE ready", app.config.play_intro, app.config.play_music, app.audio and app.audio.has_bg_music)
