--[[ Copyright (c) 2009 Peter "Corsix" Cawley

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE. --]]

---- Primitive class system ---------------------------------------------------
-- Declaring a class:
--  class "Name"
-- OR
--  class "Name" (SuperclassName)
--
--  ---@type Name
--  local Name = _G["Name"]
--
--  function Name:Name(arguments)
--    self:SuperclassName(arguments) -- required when there is a superclass
--    --(constructor)--
--  end
--  function Name:method(arguments)
--    --(generic method)--
--  end
--
-- Creating a class instance:
--  variable = Name(constructor_arguments)
--
-- Classes can also be made by "adopting" a table - taking an existing table
-- and turning it into a class instance, rather than always creating a new
-- table when the constructor is called. To enable this, put "{}" after the
-- class declaration, as in:
--  class "NameWhichAdopts" {}
-- Then the first argument to the constructor is treated as a table to turn
-- into an instance of the class, as in:
--  variable = NameWhichAdopts{named_constructor_argument = 42, another = 43}
--
-- Using a class instance:
--  variable:method(arguments)
-- OR
--  Name.method(variable, arguments)
--
-- The latter form can be used to call a method of a superclass when the
-- subclass overrides it with a method of the same name.
-- C code does not use this file, but does use the same syntax for creating a
-- class instance and calling methods on it.

local setmetatable, getmetatable, type
    = setmetatable, getmetatable, type

local function define_class(name, super, adopts_self)
  local mt = {}

  local function new_class(methods, ...)
    local constructor = methods[name]
    local self
    if adopts_self and ... then
      self = setmetatable(..., mt)
      constructor(...)
    else
      self = setmetatable({}, mt)
      constructor(self, ...)
    end
    return self
  end

  local methods = {}
  local methods_mt = {}

  mt.__index = methods
  setmetatable(methods, methods_mt)
  if super ~= nil then
    methods_mt.__index = super
  end
  methods_mt.__call = new_class
  methods_mt.__class_name = name

  methods._metatable = mt
  _G[name] = methods
end

strict_declare_global "class"
class = destrict(function(_, name)
  define_class(name)
  local adopts_self = false
  local super = nil

  local function extend(arg)
    if type(arg) == "table" and next(arg) == nil and not getmetatable(arg) then
      -- {} decorator
      adopts_self = true
    else
      -- (Superclass) decorator
      if arg == nil then
        error("Superclass not defined at subclass definition")
      end
      super = arg
    end
    define_class(name, super, adopts_self)
    return extend
  end
  return extend
end)
class = setmetatable({}, {__call = class})

-- class.is - Tests if a given class object (first parameter) is an instance
-- of (something derived from) a given type (second parameter).
-- For example:
-- class "something" (base)
-- class "something_else"
-- variable = something()
-- class.is(variable, something) --> true
-- class.is(variable, base) --> true
-- class.is(variable, something_else) --> false
-- The answers are kept for each pair of classes: classes do not change.
local known = setmetatable({}, {__mode = "k"})
local getmetatable = getmetatable
function class.is(instance, class)
  if instance == nil then
    return false
  end
  if instance == class then
    return true
  end
  local mt = getmetatable(instance)
  local first = mt and mt.__index
  if not first or class == nil then
    return false
  end
  local answers = known[first]
  if not answers then
    answers = {}
    known[first] = answers
  end
  local answer = answers[class]
  if answer == nil then
    answer = false
    local methods = first
    while methods do
      if methods == class then
        answer = true
        break
      end
      mt = getmetatable(methods)
      methods = mt and mt.__index
    end
    answers[class] = answer
  end
  return answer
end

-- class.name - Get the name of a class
-- For example:
-- class "something"
-- class.name(something) --> "something"
function class.name(class)
  local mt = getmetatable(class)
  return mt and mt.__class_name
end

-- class.superclass - Get the superclass of a class
-- For example:
-- class "something" (base)
-- class.superclass(something) --> base
function class.superclass(class)
  return getmetatable(class).__index
end

-- class.type - Get the typename of a class instance
-- For example:
-- class "something" (base)
-- variable = something()
-- class.type(variable) --> "something"
function class.type(instance)
  local mt = getmetatable(instance)
  if not mt then
    return nil
  end
  local methods_mt = getmetatable(mt.__index)
  if not methods_mt then
    return nil
  end
  return methods_mt.__class_name
end

-- class.flatten - Give a class, and all derived from it, the methods that they
-- inherit, so that finding one takes one step. For when all files are loaded:
-- a method that is replaced later on stays as it was in the derived classes.
-- unset names fields that are often asked for but seldom set, and never compared
-- with nil: every class says false for them, else each question goes through the
-- whole line of classes.
local copied = {}
function class.flatten(base, unset)
  local list = {}
  for name, methods in pairs(_G) do
    if type(methods) == "table" and class.name(methods) == name and
        not copied[methods] and class.is(methods, base) then
      list[#list + 1] = methods
    end
  end
  for _, methods in ipairs(list) do
    local mine = {}
    local parent = methods ~= base and class.superclass(methods)
    while parent do
      for k, v in pairs(parent) do
        if type(v) == "function" and rawget(methods, k) == nil then
          mine[k] = v
        end
      end
      for k, v in pairs(mine) do
        if rawget(methods, k) == nil then methods[k] = v end
      end
      parent = parent ~= base and class.superclass(parent)
    end
    for _, k in ipairs(unset or {}) do
      if rawget(methods, k) == nil then methods[k] = false end
    end
    copied[methods] = mine
  end
end

-- class.isCopied - Whether class.flatten put this method in this class
function class.isCopied(methods, name)
  return copied[methods] ~= nil and copied[methods][name] ~= nil
end
