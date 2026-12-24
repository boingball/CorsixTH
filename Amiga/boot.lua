-- Starts CorsixTH on the Amiga: everything is beside the program, the original
-- game's files are in the drawer HOSP, and its main palette is used throughout.
local getenv = os.getenv
os.getenv = function(name)
  if name == "XDG_CONFIG_HOME" then return "PROGDIR:Config" end
  return getenv(name)
end
io.stdout:setvbuf("no")
require "TH"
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
return assert(loadfile("PROGDIR:CorsixTH.lua"))("--config-file=PROGDIR:Config/config.txt",
    "--hotkeys-file=PROGDIR:Config/hotkeys.txt", ...)
