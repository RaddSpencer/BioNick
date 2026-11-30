// Title Update #1 (1.1.0) behaviour on the 1.0.0 game, written as our own Lua. The update itself is not used or needed.
//
// The official update reworked Easy and Medium ("wimp difficulty" in its scripts) and fixed a few things on every difficulty. This file reproduces
// what it does by wrapping the 1.0.0 game's own Lua classes once they exist. Each class is patched once (a bcr_tu1 marker on the class table); the
// game's class() looks methods up through metatables, so a patched method also reaches existing objects and subclasses that don't override it.
// hooks.cpp runs tu1_lua_chunk() from the game's Lua thread every frame until everything is in place, then every 30 frames (the Lua state can be
// rebuilt when a game starts, which drops the patches). The "update" setting in bcr1.ini turns it off (1.0.0 behaviour).
//
// Easy and Medium in campaign and top-down levels (GameManager:patch_setting("wimp_difficulty")):
//   - lives never run out; the life counter is hidden
//   - a fall, or a hit from spikes and other harmful tiles, puts the player back on the last solid ground with their health, invincible for 3 s
//   - the arm can be let out while hanging or swinging (the Block input), up to 200 units, stopping at the ground
//   - swinging into a wall turns the swing around instead of knocking the player off, when the claw is close above
//   - switches stay on after a respawn; part of the final level is skipped
//   - destructible cave walls are solid ("help blocks": each is swapped for the game's own _static twin while the level loads, see to_static)
// Every difficulty: electric plates stay in their first on/off state, vertical electric beams push back the way the player came, boss and ending
// music fixes, and the smaller menu fixes listed at their code.
#include <cstdint>
#include <string>

namespace {

const char* const kTu1Lua = R"LUA(
rawset(_G, "bcr_tu1_install", function()
local T = rawget(_G, "bcr_tu1")
if type(T) ~= "table" then T = { botpush = 0 } rawset(_G, "bcr_tu1", T) end
-- Debug trace for tests: the BCR1_LUARUN probe can read and clear T.tr.
T.trace = function(s) T.tr = T.tr or {} if #T.tr < 50 then T.tr[#T.tr + 1] = s end end
local G = function(n) return rawget(_G, n) end
-- The game runs its Lua with strict globals and without some base functions (pcall among them): look them up, with stand-ins.
local pcall = G("pcall") or function(f, ...) return true, f(...) end
local error = G("error") or function(e) end
local rawequal = G("rawequal") or function(a, b) return a == b end
local getmetatable = G("getmetatable") or function() return nil end
local setmetatable = G("setmetatable")
local unpack = G("unpack") or (table and table.unpack)
local function gm() local m = G("managers") return m and m.game end
local function wimp() local g = gm() return g and g.patch_setting and g:patch_setting("wimp_difficulty") and true or false end
local function coop() local g = gm() return g and g.coop and g:coop() end
local function now() return TimerManager:game():time() end
local function has(list, v) for _, x in ipairs(list) do if x == v then return true end end return false end
local patched = 0
local function patch(name, fn)
  local c = G(name)
  if type(c) == "table" and not rawget(c, "bcr_tu1") then rawset(c, "bcr_tu1", true) fn(c) patched = patched + 1 end
end

-- Save data: a patch_data table in the game manager, kept in the save next to the game manager's own data (the same place the official update uses,
-- so saves move between the two).
local function init_patch_data(self)
  local gl = G("Global") and Global.GameManager
  self._patch_data = (gl and gl.patch_data) or rawget(self, "_patch_data") or {}
  if gl then gl.patch_data = self._patch_data end
end
patch("GameManager", function(C)
  C.patch_setting = function(self, k)
    local pd = rawget(self, "_patch_data") or {}
    if k == "wimp_difficulty" then
      if not pd[k] then
        local d = self:difficulty()
        if type(d) ~= "number" or d > 2 then return false end
      end
      return self._mode == "campaign" or self._mode == "topdown"
    end
    return pd[k]
  end
  C.set_patch_setting = function(self, k, v)
    if type(rawget(self, "_patch_data")) ~= "table" then init_patch_data(self) end
    self._patch_data[k] = v
  end
  local init_game_data, save, load, lives, dead = C.init_game_data, C.save, C.load, C.player_lives, C.player_dead
  C.init_game_data = function(self, ...) local r = init_game_data(self, ...) init_patch_data(self) return r end
  C.save = function(self, data, slot, ...)
    local r = save(self, data, slot, ...)
    local d = data and data[slot]
    if type(d) == "table" and type(d.GameManager) == "table" then d.GameManager.patch_data = rawget(self, "_patch_data") end
    return r
  end
  C.load = function(self, data, slot, ...)
    local r = load(self, data, slot, ...)
    local d = data and data[slot]
    local pd = type(d) == "table" and type(d.GameManager) == "table" and d.GameManager.patch_data
    if type(pd) == "table" then
      if type(rawget(self, "_patch_data")) ~= "table" then init_patch_data(self) end
      for k, v in pairs(pd) do self._patch_data[k] = v end
    end
    return r
  end
  C.player_lives = function(self, id, ...)
    if self:patch_setting("wimp_difficulty") then return self._game_data.player_lives_start end
    return lives(self, id, ...)
  end
  C.player_dead = function(self, id, ...)       -- the life is not taken: the original takes one, so one is added first
    if (self._mode == "campaign" or self._mode == "topdown") and self:patch_setting("wimp_difficulty") then
      local l = self._game_data and self._game_data.player_lives
      if type(l) == "table" and type(l[id]) == "number" then l[id] = l[id] + 1 end
    end
    return dead(self, id, ...)
  end
end)
do local g = gm() if g and type(rawget(g, "_patch_data")) ~= "table" then init_patch_data(g) end end

-- Where the player comes back after a fall: the level keeps its own copy of the last solid ground, rounded to the 100-unit tile grid, and not taken
-- from moving or dangerous things.
local kNoGround = { "elevator_lift", "walkway_airvent_01", "walkway_airvent_02", "spike_block_b_1m_bottom", "trap_retracting_1m", "trap_retracting_2m", "moving_platform" }
local kStatic = { wall_cave_destroyable_hidden = "wall_cave_destroyable_hidden_static", wall_cave_destroyable = "wall_cave_destroyable_static" }
-- Easy and Medium only, as in TU1. The _static units are in the 1.0 game's unit list (data/units/world/special/u_special.xmb: static units with
-- the same models), so nothing has to be added. They must be spawned before the culling octree is built, as TU1's load_new_world does: spawning
-- them into a finished world crashed the engine (Area 04 on Easy/Medium), so load_new_world below holds back the game's build_tree until the swap.
local function to_static() if wimp() then return kStatic end return {} end

-- Destructible cave walls: a solid copy is spawned in place of each one when the level loads, and the original is moved out of play (slot 0).
local function make_static(self, list)
  local map = to_static()
  T.static = T.static or {}
  for _, u in ipairs(list or {}) do
    local nm = alive(u) and map[u:name()]
    if nm then
      local s = World:spawn_unit(nm, u:position(), u:rotation())
      s:unit_data().tile_array_ids = u:unit_data().tile_array_ids
      u:set_slot(0)
      World:culling_octree():add_unit(s)
      local ud = s:unit_data()
      if ud.material and ud.material ~= "default" then s:set_material_config(ud.material) end
      if ud.variation and ud.variation ~= "default" then managers.sequence:run_sequence_simple2(ud.variation, "change_state", s) end
      if ud.tile_array_ids and self._tile_array then for _, id in ipairs(ud.tile_array_ids) do self._tile_array[id] = s end end
      T.static[#T.static + 1] = s
      T.static_any = true
    end
  end
end
patch("LevelManager", function(C)
  C.set_swing_death = function(self, on, health) T.trace("swing_death " .. tostring(on) .. " health=" .. tostring(health)) self._swing_death = on self._swing_health = health end
  C.set_last_onground_position = function(self, pos, ground)
    if managers.game:game_mode_name() == "topdown" then self._last_onground_position = pos return end
    if not alive(ground) then return end
    local f = math.floor
    self._last_onground_position = Vector3(100 * f(pos.x / 100 + 0.5), 100 * f(pos.y / 100 + 0.5), 100 * f(pos.z / 100 + 0.5) - 50)
  end
  local load_new_world, reload_dynamics, load_sub_level = C.load_new_world, C.reload_dynamics, C.load_sub_level
  -- TU1's order: statics, then the dynamics, then the solid copies, and only then the culling octree is built. The 1.0 function builds the octree
  -- between the statics and the dynamics, so for this call its World:culling_octree():build_tree() is held back (World is a stand-in that passes
  -- everything else through), and when load_units has returned the dynamics the copies are made and the octree built, as TU1 does.
  C.load_new_world = function(self, ...)
    T.static = {} T.static_any = false
    if not next(to_static()) then return load_new_world(self, ...) end
    local realWorld = World
    local held, swapped = false, false
    local octree = realWorld:culling_octree()
    local oct = setmetatable({}, { __index = function(_, k)
      if k == "build_tree" then return function() held = true end end
      local v = octree[k]
      if type(v) == "function" then return function(_, ...) return v(octree, ...) end end
      return v
    end })
    local world = setmetatable({}, { __index = function(_, k)
      if k == "culling_octree" then return function() return oct end end
      local v = realWorld[k]
      if type(v) == "function" then return function(_, ...) return v(realWorld, ...) end end
      return v
    end })
    local load_units = self.load_units
    rawset(self, "load_units", function(s, data, kind, ...)
      local list = load_units(s, data, kind, ...)
      if kind == "dynamics" and not swapped then
        swapped = true
        rawset(_G, "World", realWorld)
        make_static(s, list)
        if held then held = false realWorld:culling_octree():build_tree() end
      end
      return list
    end)
    rawset(_G, "World", world)
    local ok, r = pcall(load_new_world, self, ...)
    rawset(_G, "World", realWorld)
    rawset(self, "load_units", nil)
    if held then realWorld:culling_octree():build_tree() end
    if not ok then error(r, 0) end
    -- TU1's dynamics loop works on the solid copy in place of the original, so the level's tile array ends up pointing at the copies. The 1.0 loop
    -- ran after the swap and pointed those tiles at the originals (now out of play): point them back at the copies.
    if self._tile_array then
      for _, s in ipairs(T.static or {}) do
        local ids = alive(s) and s:unit_data().tile_array_ids
        if ids then for _, id in ipairs(ids) do self._tile_array[id] = s end end
      end
    end
    return r
  end
  -- As TU1's reload_dynamics: when the dynamics are loaded again from the level's data (_world_dynamics set), a reloaded original that has a solid
  -- copy goes straight out of play (slot 0) and is not put in the tile array. (The other path, creating the dynamics world again, is as in 1.0.)
  C.reload_dynamics = function(self, ...)
    local map = to_static()
    if not (next(map) and self._world_dynamics) then return reload_dynamics(self, ...) end
    local sd = G("script_data")
    local ta = sd and sd.tile_array
    local set_unit = type(ta) == "table" and ta.set_unit
    local own = set_unit and rawget(ta, "set_unit")
    if set_unit then rawset(ta, "set_unit", function(t, u, ...) if alive(u) and map[u:name()] then return end return set_unit(t, u, ...) end) end
    local ok, r = pcall(reload_dynamics, self, ...)
    if set_unit then rawset(ta, "set_unit", own) end
    if not ok then error(r, 0) end
    for _, u in ipairs((self._world and self._world.dynamics) or {}) do
      if alive(u) and map[u:name()] then u:set_slot(0) end
    end
    return r
  end
  C.load_sub_level = function(self, name, pos, ...)
    local swing = wimp() and self._swing_death and not string.find(tostring(self._current_level), "boss_rooms") and not coop()
    T.trace("load_sub_level " .. tostring(name) .. " pos=" .. tostring(pos) .. " swing=" .. tostring(swing) .. " level=" .. tostring(self._current_level))
    if not swing then return load_sub_level(self, name, pos, ...) end
    self._swing_death = false
    local ground = self._last_onground_position
    local pm = managers.player
    if ground then
      local tp, ep = pm.teleport_players, self.set_elevator_pos
      rawset(pm, "teleport_players", function(s, p, ...) return tp(s, ground, ...) end)
      rawset(self, "set_elevator_pos", function(s, p, ...) return ep(s, ground, ...) end)
    end
    local ok, r = pcall(load_sub_level, self, name, pos, ...)
    rawset(pm, "teleport_players", nil) rawset(self, "set_elevator_pos", nil)
    if not ok then error(r, 0) end
    if ground and not pos then pm:teleport_players(ground) self:set_elevator_pos(ground) end
    local p = pm:get_player()
    if p then
      T.trace("respawn invincible, player=" .. tostring(p))
      p:base():set_invincible_respawn(3)
      T.trace("respawn timer=" .. tostring(p:base()._invincible_timer))
      if self._swing_health then p:damage():set_health(self._swing_health) end
    end
    self._swing_health = false
    return r
  end
end)
-- (A level already loaded when this patch arrives keeps its destructible walls: the copies can only be made while the level loads.)
T.static = T.static or {}

patch("PlayerData", function(C)
  local init = C.init
  C.init = function(self, ...) local r = init(self, ...) self._MAX_WHEEL_OUT_LENGTH = 200 return r end
end)

local function onground_copy(self, pos, force)
  local tile = managers.level._tile_array and managers.level._tile_array:get_tile(pos - Vector3(0, 0, 50))
  local tu = tile and tile.unit
  if not (alive(self._ground_unit) and alive(tu)) then return end
  if has(kNoGround, self._ground_unit:name()) or has(kNoGround, tu:name()) then return end
  local seg = self._machine:segment_state("body_base")
  local slash = string.find(seg, "/")
  local top = slash and string.sub(seg, 1, slash - 1) or seg
  if not force then
    if top ~= "onground" or string.find(seg, "/con") or string.find(seg, "crouch") or self._invincible_timer then return end
    if self._max_invincible_time and now() < self._max_invincible_time then return end
  end
  managers.level:set_last_onground_position(pos, self._ground_unit)
end
patch("Player", function(C)
  local init, update, ccb, push, move_player = C.init, C.update, C.check_camera_bounds, C.push, C.move_player
  C.set_invincible_respawn = function(self, t)
    self:set_invincible(t)
    local d = self._unit:damage()
    d:init_flash(Vector3(1, 1, 1))
    self._invincible_timer = now() + t
    d:set_normal_color(0.2, Vector3(1, 1, 1))
  end
  C.init = function(self, ...)        -- a pad that is already unplugged when the player spawns: no "controller unplugged" message for it
    local r = init(self, ...)
    local hw = self._controller and self._controller._ctrl_hw
    if alive(hw) and not hw:connected() then
      if not (self._disconnected or managers.menu._current_menu or managers.menu._menu_notice or self._unplug_message_shown) then self._unplug_message_shown = true end
    else
      self._unplug_message_shown = false
    end
    return r
  end
  C.update = function(self, unit, t, dt, ...)
    if self._invincible_timer then       -- flashing while invincible after a respawn
      local left = self._invincible_timer - now()
      if left > 0 then unit:damage():set_normal_color(0.1 + 0.1 * math.sin(left * 800), Vector3(1, 1, 1))
      else self._invincible_timer = nil unit:damage():set_normal_color(0, nil) end
    end
    local upd = self._upd
    local before, check = upd and rawget(upd, "_last_onground_position"), self._next_grnd_spawn_check_time
    local r = update(self, unit, t, dt, ...)
    local after = upd and rawget(upd, "_last_onground_position")
    if check ~= self._next_grnd_spawn_check_time and after and not rawequal(before, after) then onground_copy(self, after, false) end
    return r
  end
  C.move_player = function(self, pos, ...)
    local r = move_player(self, pos, ...)
    if self._upd and self._upd._last_onground_position then onground_copy(self, self._upd._last_onground_position, true) end
    return r
  end
  C.check_camera_bounds = function(self, ...)   -- falling off the bottom of the screen counts as a fall death
    local die, died, health = self.die, false, nil
    rawset(self, "die", function(s, ...) health = s._unit:damage():health() died = true return die(s, ...) end)
    local ok, r = pcall(ccb, self, ...)
    rawset(self, "die", nil)
    if not ok then error(r, 0) end
    -- only a real death: with God Mode (Damage._god_mode) die() puts the player back on solid ground instead, and nothing would clear the flag
    if died and self._dead then managers.level:set_swing_death(true, health) end
    return r
  end
  C.push = function(self, vel, from_bot, ...)     -- robots can't shove the player around while they are invincible after a respawn
    if self._invincible_timer and (from_bot or T.botpush > 0) then return end
    return push(self, vel, ...)
  end
end)
local function botpush(name, fns)
  patch(name, function(C)
    for _, f in ipairs(fns) do
      local o = C[f]
      if o then C[f] = function(...) T.botpush = T.botpush + 1 local ok, r = pcall(o, ...) T.botpush = T.botpush - 1 if not ok then error(r, 0) end return r end end
    end
  end)
end
botpush("MaxiBot", { "check_collision", "check_player_inside", "update" })
botpush("MiniBotPowerPushMode", { "fire_shot" })

-- Spikes and other harmful tiles count like a fall on Easy and Medium (any unit's damage, as in the update).
patch("Damage", function(C)
  local take = C.take_damage
  C.take_damage = function(self, kind, amount, ...)
    if kind == "tile_collision" and wimp() and not coop() then
      local a = amount or 0
      if self._damage_multipliers and self._damage_multipliers[kind] then a = a * self._damage_multipliers[kind] end
      local hurts = a < 0
      if not hurts then
        if self._god_mode then a = 0 end
        hurts = a - (self._defence_value or 0) > 0
      end
      if hurts then managers.level:set_swing_death(true, self._health) self._health = 0 end
    end
    return take(self, kind, amount, ...)
  end
end)

-- Letting the arm out (Block while hanging or swinging).
patch("RopeControl", function(C)
  local update_rope, init_reel_in, disconnect = C.update_rope, C.init_reel_in, C.disconnect
  C.hit_ground = function(self)
    local b = self._unit:base()
    if b:ground_check(b._pos) then return true end
  end
  C.init_wheel_out = function(self)
    if not wimp() or self:hit_ground() then return end
    local pd = self._unit:player_data()
    if self._rope_length >= pd._MAX_WHEEL_OUT_LENGTH then return end
    local st = self._unit:base()._current_state_name
    if st ~= "hanging" and st ~= "swinging" then return end
    self._reel_in = false
    self._wheel_out = true
    self._claw_unit:play_at("reel_in", "sound")
    if st == "hanging" then
      self._claw_unit:play_at("reel_in_loop", "sound")
      self._speed = -pd._REEL_IN_SPEED
    else
      self._speed = -pd._REEL_IN_SPEED_SWINGING
    end
  end
  C.update_rope = function(self, unit, t, dt, ...)
    if self._wheel_out and not self._reel_in and self._extended then
      local max = self._unit:player_data()._MAX_WHEEL_OUT_LENGTH
      self._rope_length = math.clamp(self._rope_length + self._speed * dt, 0, max)
      if self._rope_length >= max or self:hit_ground() then
        self._claw_unit:play_at("reel_in_end", "sound")
        self._claw_unit:stop("reel_in_loop")
        self._wheel_out = false
      end
    end
    return update_rope(self, unit, t, dt, ...)
  end
  C.init_reel_in = function(self, ...)      -- the reel-in loop starts before the reel-in sound (1.0.0 had them the other way round)
    local cu = self._claw_unit
    local mt = cu and getmetatable(cu)
    local idx = type(mt) == "table" and mt.__index
    local pa = type(idx) == "table" and rawget(idx, "play_at")
    if type(pa) ~= "function" then return init_reel_in(self, ...) end
    local held = {}
    rawset(idx, "play_at", function(u, cue, obj, ...)
      if rawequal(u, cu) and (cue == "reel_in" or cue == "reel_in_loop") then held[#held + 1] = { cue, obj } return end
      return pa(u, cue, obj, ...)
    end)
    local ok, r = pcall(init_reel_in, self, ...)
    rawset(idx, "play_at", pa)
    if #held == 2 and held[1][1] == "reel_in" and held[2][1] == "reel_in_loop" then held[1], held[2] = held[2], held[1] end
    for _, h in ipairs(held) do pa(cu, h[1], h[2]) end
    if not ok then error(r, 0) end
    return r
  end
  C.disconnect = function(self, ...) self._wheel_out = false return disconnect(self, ...) end
end)
local function wheel_out_input(self, state)
  local c = self._ctrl
  if not c or self._base._current_state_name ~= state then return end
  if c:get_input("rope_pressed") then return end
  local pd = self._unit:player_data()
  if c:get_input("block_pressed") or pd.wheel_out_btn_cue then
    pd.wheel_out_btn_cue = false
    self._rope_control:init_wheel_out()
  end
end
patch("PlayerHanging", function(C)
  local un = C.update_normal
  C.update_normal = function(self, ...) local r = un(self, ...) wheel_out_input(self, "hanging") return r end
end)
patch("PlayerSwinging", function(C)
  local un, uwc = C.update_normal, C.update_wall_collision
  C.update_normal = function(self, ...) local r = un(self, ...) wheel_out_input(self, "swinging") return r end
  C.update_wall_collision = function(self, unit, t, dt, ...)   -- swinging into a wall with the claw close above turns the swing around
    if wimp() then
      local base = self._base
      local pos = base._pos + base._collision_offset
      local wx = base:wall_check(pos, dt, { ignore_tile_type = 2, upper_tile_type = 2 })
      if wx and ((pos.x <= wx and self._angle_speed < 0) or (wx <= pos.x and self._angle_speed > 0)) then
        local d = self._rope_control._claw_unit:position() - self._unit:position()
        local near = (d.x < 62 and self._angle_speed > 0) or (-62 < d.x and self._angle_speed < 0)
        if near and self._machine:segment_state("body_base") ~= "inair/con/kickstart" then
          base._unit:play_at("foley_drastic", "sound")
          self._kickstart = false
          self._angle_speed = -self._angle_speed
          base:flip_rotation()
          base:play_redirect("flip", true)
          local pd = self._unit:player_data()
          pd._max_swing_pos = self._pos
          pd.reel_in_btn_cue = false
          self._rope_control:init_reel_in()
          return
        end
      end
    end
    return uwc(self, unit, t, dt, ...)
  end
end)

-- Electric beams: a vertical beam pushes the player back the way they came, and on Easy and Medium its hit counts like spikes.
-- Electric plates: they keep the on or off state they start in (the update dropped their timed switching).
patch("TrapElectricBeam", function(C)
  local up = C.update
  C.update = function(self, ...) T.beam = self local ok, r = pcall(up, self, ...) T.beam = nil if not ok then error(r, 0) end return r end
end)
patch("ElectricPlate", function(C)
  local up = C.update
  C.update = function(self, ...)
    local on, off = self._on_timer, self._off_timer
    if on then self._on_timer = math.huge elseif off then self._off_timer = math.huge end
    local ok, r = pcall(up, self, ...)
    if on and self._on_timer == math.huge then self._on_timer = on elseif off and self._off_timer == math.huge then self._off_timer = off end
    if not ok then error(r, 0) end
    return r
  end
end)
do
  local D = G("Damage")
  if D and not rawget(D, "bcr_tu1_beam") then
    rawset(D, "bcr_tu1_beam", true)
    local add = D.add_damage
    D.add_damage = function(self, kind, amount, src, dir, t, attacker, ...)
      local b = T.beam
      if b and attacker == b and b._angle == 0 then
        local u = self._unit
        local ub = u and u.base and u:base()
        if ub and ub._dir then dir = -ub._dir end
        if wimp() then kind = "tile_collision" end
      end
      return add(self, kind, amount, src, dir, t, attacker, ...)
    end
  end
end

-- Runs f with t[k] replaced by v for the duration, putting back exactly what was stored in t itself (often nothing: an inherited method).
local function with_field(t, k, v, f, ...)
  local old = rawget(t, k)
  rawset(t, k, v)
  local res = { pcall(f, ...) }
  rawset(t, k, old)
  if not res[1] then error(res[2], 0) end
  return unpack(res, 2)
end

-- Levels: on Easy and Medium, generic switches in the tunnels_02 level come back on after a respawn, and the last part of the final level
-- (albatros_b) is skipped.
local function start_triggered(em)
  em.start_triggered = {}
  if wimp() then table.insert(em.start_triggered, "generic_switch") end
end
patch("EventManager", function(C)
  local init = C.init
  C.init = function(self, ...) local r = init(self, ...) start_triggered(self) return r end
end)
do local m = G("managers") local em = m and m.event if em and rawget(em, "start_triggered") == nil then start_triggered(em) end end
patch("Event", function(C)
  local load_start = C.load_start
  C.load_start = function(self, force, ...)
    local r = load_start(self, force, ...)
    local st = managers.event.start_triggered
    if st and self._param and has(st, self._param[1]) and string.find(tostring(managers.level:level_name()), "tunnels_02") then self._unit:base():activate() end
    return r
  end
  C.set_noreload_recursive = function(self)
    self._noreload = true
    for _, a in pairs(self._actions or {}) do managers.event:event(a.id):set_noreload_recursive() end
  end
end)
patch("RunManager", function(C)
  local run_level = C.run_level
  C.run_level = function(self, name, ...)
    if wimp() and name == "albatros_b" then name = "albatros_c" end
    return run_level(self, name, ...)
  end
end)

-- Helicopter boss: its music is loaded with the boss and started cleanly when the fight begins; players near the boss who are hanging, swinging
-- or in the air are moved next to the closest player too, not only players far away.
patch("HynkelCopter", function(C)
  local init = C.init
  C.init = function(self, ...)
    local mm = managers.music
    mm:load_song("music_leader_theme", "music_sound")
    mm:load_song("music_outro_1", "music_sound")
    mm:load_song("music_outro_2", "music_sound")
    return init(self, ...)
  end
  C.start_music = function(self)
    managers.music:stop_all_songs()
    for _, s in pairs(Sound:playing_in_sphere()) do if s:cue() ~= "leader_loop" then s:stop() end end
    managers.transition:fade_music(0.1, 0, function()
      managers.music:play("music_leader_theme")
      managers.music:play("leader_ambience", true)
    end)
  end
  C.activate_event = function(self)
    managers.transition:fade_music(0.5, 1, function() self:start_music() end)
    self:change_state("enter")
  end
end)
patch("HynkelCopterEnter", function(C)
  local enter = C.enter
  C.enter = function(self, ...)
    local closest = self._base:closest_enemy()
    local moved = false
    for _, p in ipairs(managers.player:get_players()) do
      if p ~= closest and (self._unit:position() - p:position()):length() <= 3000 then
        local st = p:base()._current_state_name
        if st == "hanging" or st == "swinging" or st == "inair" then
          p:base():move_player(closest:position() + Vector3(200, 0, 0))
          moved = true
        end
      end
    end
    if moved then managers.camera:move_instant() end
    return enter(self, ...)
  end
end)

-- Ending and credits music: the ending plays the first outro track (it was the credits theme), and the credits go on to the second one when it ends.
patch("IntroDialog", function(C)
  local open = C.open
  C.open = function(self, ...)
    local mm = managers.music
    local swap = function(n) if n == "music_credits" then return "music_outro_1" end return n end
    local ls, pl, ip = mm.load_song, mm.play, mm.is_playing
    local r = with_field(mm, "load_song", function(s, n, ...) return ls(s, swap(n), ...) end,
      with_field, mm, "play", function(s, n, ...) return pl(s, swap(n), ...) end,
      with_field, mm, "is_playing", function(s, n, ...) return ip(s, swap(n), ...) end,
      open, self, ...)
    if self._song == "music_credits" then
      self._song = "music_outro_1"
      mm:load_song("music_outro_2", "music_sound")
    end
    return r
  end
end)
patch("Credits", function(C)
  local open, update = C.open, C.update
  C.open = function(self, ...) local r = open(self, ...) self._music_change_frames = 0 return r end
  C.update = function(self, ...)
    local r = update(self, ...)
    if not managers.music:is_playing("music_outro_1") then
      self._music_change_frames = (self._music_change_frames or 0) + 1
      if self._music_change_frames == 1 then
        managers.music:stop_all_songs()
        for _, s in pairs(Sound:playing_in_sphere()) do s:stop() end
      elseif self._music_change_frames == 5 then
        managers.music:play("music_outro_2")
      end
    end
    return r
  end
end)

-- Challenge room terminal: its menu opens 0.7 s after the fade starts, on the terminal's own timer, instead of from the fade's end callback.
patch("ChallangeComputer", function(C)
  local update = C.update
  C.update = function(self, unit, t, ...)
    if self._open_menu_timer and self._open_menu_timer < t then
      self._open_menu_timer = nil
      self:open_menu()
      return
    end
    local tr = managers.transition
    local fade = tr.fade
    return with_field(tr, "fade", function(s, a, b, cb, ...)
      if type(cb) == "function" then self._open_menu_timer = t + 0.7 return fade(s, a, b, nil, ...) end
      return fade(s, a, b, cb, ...)
    end, update, self, unit, t, ...)
  end
end)

-- Notices: a button still held when a notice opens doesn't close it straight away.
patch("NoticeMenu", function(C)
  local open, close_check = C.open, C.close_check
  C.open = function(self, ...) self._first_frame = true return open(self, ...) end
  C.close_check = function(self, ...)
    if self._first_frame and not self._closed then
      self._first_frame = false
      return with_field(self, "_controller", nil, close_check, self, ...)
    end
    self._first_frame = false
    return close_check(self, ...)
  end
end)

-- Versus: the upgraded Joe gun keeps the normal magazine.
patch("Joegun", function(C)
  local fire_upgrade = C.fire_upgrade
  C.fire_upgrade = function(self, ...)
    local tw = self._tweaks
    if tw and managers.game:game_mode_name() == "death_match" then return with_field(tw, "upgraded_magsize", tw.magsize, fire_upgrade, self, ...) end
    return fire_upgrade(self, ...)
  end
end)

-- Inventory: with unlimited lives the life counter shows only the 1-up icon, centred.
patch("InventoryLives", function(C)
  local init = C.init
  C.init = function(self, ...)
    if not wimp() then return init(self, ...) end
    local HF = G("HudFrame")
    local ip = HF.internal_panel
    return with_field(HF, "internal_panel", function(hf, ...)
      local p = ip(hf, ...)
      return setmetatable({}, { __index = function(_, k)
        if k == "text" then return function() end end
        if k == "bitmap" then return function(_, cfg) local b = p:bitmap(cfg) b:set_center_x(p:w() / 2) return b end end
        local v = p[k]
        if type(v) == "function" then return function(_, ...) return v(p, ...) end end
        return v
      end })
    end, init, self, ...)
  end
end)

-- Main menu: each difficulty button shows a description of the difficulty in a box below the list while it is selected.
local kExplain = {
  mm_easy = "Unlimited lives. A fall, spikes or other hazards put you back on the last solid ground you stood on.$nl;Press $btn_block; while hanging or swinging to let the bionic arm out, and swinging into a wall turns you around instead of knocking you off.$nl;Enemies are easy to beat, and some walls you would have to blast through are solid ground instead.",
  mm_medium = "Unlimited lives. A fall, spikes or other hazards put you back on the last solid ground you stood on.$nl;Press $btn_block; while hanging or swinging to let the bionic arm out, and swinging into a wall turns you around instead of knocking you off.$nl;Enemies put up a fair fight.",
  mm_hard = "Limited lives. When you die, you start again from the last checkpoint.$nl;Enemies are tough.",
  mm_insane = "Limited lives. When you die, you start again from the last checkpoint.$nl;Enemies are as tough as they get.",
}
local function explain_text(id)
  local s = kExplain[id]
  if not s then return nil end
  return (string.gsub(s, "%$nl;", "\n"))
end
patch("MainMenu", function(C)
  local close = C.close
  C.close = function(self, ...)
    local r = close(self, ...)
    if self._bcr_diff_ws then Overlay:newgui():destroy_workspace(self._bcr_diff_ws) self._bcr_diff_ws = nil end
    return r
  end
end)
patch("MenuButton", function(C)
  local init, update, update_inactive, close = C.init, C.update, C.update_inactive, C.close
  C.init = function(self, menu, ...)
    local r = init(self, menu, ...)
    local d = self._data
    local txt = d and d.callback == "start_map" and explain_text(d.loc_id)
    if txt and type(menu) == "table" then
      if not menu._bcr_diff_ws then
        menu._bcr_diff_ws = managers.api:create_gui(Overlay:newgui())
        menu._bcr_diff_ws:set_timer(TimerManager:wall())
      end
      local root = menu._bcr_diff_ws:panel()
      local p = root:panel({ x = 250, y = 300, w = 500, h = 350 })
      p:set_visible(false)
      p:rect({ color = Color(1, 0.6, 0, 0), layer = 0 })
      p:rect({ x = 3, y = 3, w = p:w() - 6, h = p:h() - 6, color = Color(1, 0, 0, 0), layer = 1 })
      local color = Color(0, 0.9, 0.9, 0.9)
      local tp = p:panel({ x = 10, y = 10, w = p:w() - 20, h = p:h() - 20 })
      local text_panel, text = Hud.create_text_multi_line({ panel = tp, text = txt, font = "bcfont_44", font_size = 30, x = 0, w = tp:w(), y = 0, h = tp:h(),
        color = color, layer = 2, wrap = true, word_wrap = true })
      self._bcr_d = { root = root, panel = p, text = text, text_panel = text_panel, color = color, speed = 1, visible = false }
    end
    return r
  end
  local function fade_to(d, target, dt)
    local a = d.text:color().a
    if a == target then return end
    a = math.step(a, target, d.speed * dt)
    for _, c in ipairs(d.text_panel:children()) do c:set_color(d.color:with_alpha(a)) end
  end
  C.update = function(self, t, dt, ...)
    local r = update(self, t, dt, ...)
    local d = self._bcr_d
    if d then fade_to(d, 1, dt) d.panel:set_visible(true) d.visible = true end
    return r
  end
  C.update_inactive = function(self, t, dt, ...)
    local d = self._bcr_d
    if d then d.speed = 3 end
    local r = update_inactive(self, t, dt, ...)
    if d then
      if not d.visible then fade_to(d, 0, dt) end
      d.visible = false
    end
    return r
  end
  C.close = function(self, ...)
    local r = close(self, ...)
    local d = self._bcr_d
    if d then d.root:remove(d.panel) self._bcr_d = nil end
    return r
  end
end)

-- Text fixes, applied to the player's own strings as they are looked up: Polish texts name the arm button with a token the game doesn't know
-- ($rope_btn, shown as is; the button icon is $btn_rope;), Haley is a female pilot in Polish, the German menu's Credits label is translated,
-- and the vibration option is called Vibration.
patch("LocalizerManager", function(C)
  local lookup = C.lookup
  C.lookup = function(self, id, ...)
    local s = lookup(self, id, ...)
    if type(s) ~= "string" then return s end
    if string.find(s, "$rope_btn", 1, true) then s = string.gsub(s, "%$rope_btn", "$btn_rope;") end
    if string.find(s, "twój pilot -", 1, true) then s = string.gsub(s, "twój pilot %-", "twoja pilotka -") end
    if id == "mm_rumble" and s == "Rumble" then return "Vibration" end
    if id == "mm_helpop_credits" and s == "Credits" and lookup(self, "mm_database") == "Datenbank" then return "Mitwirkende" end
    return s
  end
end)

T.patched = (T.patched or 0) + patched
return "tu1:" .. patched
end)
return bcr_tu1_install()
)LUA";

}  // namespace

const char* tu1_lua_source() { return kTu1Lua; }
