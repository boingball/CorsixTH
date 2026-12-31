-- Starts CorsixTH on the Amiga: everything is beside the program, the original
-- game's files are in the drawer HOSP, and its main palette is used throughout.
io.stdout:setvbuf("no")
require "TH"

-- Settings and saved games also live beside the program, unless that place cannot be
-- written to (a network drive or a CD): then they go to the drawer named in the
-- variable CORSIXTH_HOME, or to the RAM disk.
local getenv = os.getenv
local home = getenv("CORSIXTH_HOME")
if not home or home == "" then
  home = "PROGDIR:Config"
  local probe = io.open(home .. "/writetest", "w")
  if probe then
    probe:close()
    os.remove(home .. "/writetest")
  else
    home = "RAM:CorsixTH"
  end
end
if home ~= "PROGDIR:Config" then
  local lfs = require "lfs"
  if lfs.attributes(home, "mode") ~= "directory" then lfs.mkdir(home) end
  if not lfs.attributes(home .. "/config.txt") then
    local from = assert(io.open("PROGDIR:Config/config.txt", "r"))
    local to = assert(io.open(home .. "/config.txt", "w"))
    to:write(from:read("a"))
    from:close()
    to:close()
  end
  print("Settings and saved games are in " .. home)
  if home:sub(1, 4):upper() == "RAM:" then
    print("Copy its drawer Saves to a disk before you switch off, to keep your games.")
  end
end
os.getenv = function(name)
  if name == "XDG_CONFIG_HOME" then return home end
  return getenv(name)
end
local f = io.open("PROGDIR:HOSP/DATA/MPALETTE.DAT", "rb")
if not f then
  print("The Theme Hospital files were not found.")
  print("Copy the drawers ANIMS, DATA, DATAM, LEVELS, QDATA, QDATAM and SOUND")
  print("of your own copy of the game into the drawer HOSP beside this program.")
  os.exit(20)
end
local d = f:read("a")
f:close()
if d:sub(1, 3) == "RNC" then d = assert(require("rnc").decompress(d)) end
shim_palette(d)
-- Music is played with the original game's own AdLib instruments.
f = io.open("PROGDIR:HOSP/SOUND/SAMPLE.AD", "rb")
if f then
  shim_music = shim_instruments(f:read("a"))
  f:close()
end
return assert(loadfile("PROGDIR:CorsixTH.lua"))("--config-file=" .. home .. "/config.txt",
    "--hotkeys-file=" .. home .. "/hotkeys.txt", ...)
