// Swing controls as in Bionic Commando Rearmed 2. Unfinished, and without a setting since 1.1: only BCR1_SWING=bcr2 turns them on (settings.cpp).
//
// Classic is the game as it is. Rearmed 2 follows Rearmed 2's PlayerSwinging, PlayerHanging and PlayerOnGround:
//   - up reels all the way in (as the arm button does in Classic), also when it is already held as the claw catches; down lets the arm all the
//     way out (up to 200 units, or the length the claw caught at if longer, stopping at the ground); up stops a reel-out
//   - the arm button lets go: hanging drops off (with up held and the arm reeled in, it climbs instead); swinging launches by where in the swing
//     it is let go (more than 25 degrees past the bottom on the side the player faces: a full launch of 650 forward and 540 up, 520 and 550 with
//     the arm reeled in; earlier, or behind: only a part of the forward speed and no lift); on the ground the rope is let go
//   - hanging: the opposite direction turns round (the game's own turn); holding the facing direction for 0.2 s starts swinging forward,
//     easing in from standing still, with no backswing; up climbs only on a new press, not while it is still held after reeling in
//   - swinging moves as Rearmed 2's does: at a set speed for the angle, turning round at 67.5 degrees; with no left or right for 0.5 s it becomes a
//     pendulum whose swings up are slowed three times as much as its swings down, so each swing is lower, until the player hangs still near the
//     bottom; pressing a direction while swinging the way the player faces drives it again
//   - on the ground with the claw caught roughly level (crouching at a barrel, say): a press toward it reels in, a press away pulls the object
//     (and lets go if it can't be pulled)
//
// The game's own update of each state does the work: for that call it sees a new press of up as the arm button (its own reel-in), the arm
// button as a press of down while hanging (its own drop), does not see down or a queued reel-in, and while swinging sees no left or right
// (they only drive the let-go at the end of a swing). While swinging, the angle and speed are worked out here (swing_call) and the game's update
// runs with no speed of its own, so it only places the player on the rope, collides, animates and lands.
// The state classes are patched once (a bcr_swing marker); hooks.cpp runs the installer every frame until all are patched, then every 10
// frames, since the game can rebuild its Lua state. Each call also sets bcr_swing_mode from the setting, so a change applies within a few frames.
#include <cstdint>

namespace {

const char* const kSwingLua = R"LUA(
rawset(_G, "bcr_swing_install", function()
local G = function(n) return rawget(_G, n) end
local pcall = G("pcall") or function(f, ...) return true, f(...) end
local error = G("error") or function(e) end
local unpack = G("unpack") or (table and table.unpack)
local function bcr2() return rawget(_G, "bcr_swing_mode") == "bcr2" end   -- set by hooks.cpp from the setting before each call
local patched = 0
local function patch(name, fn)
  local c = G(name)
  if type(c) == "table" and not rawget(c, "bcr_swing") then rawset(c, "bcr_swing", true) fn(c) patched = patched + 1 end
end

-- Runs f with t[k] replaced by v, putting back exactly what t itself held (usually nothing: a method from the class).
local function with_field(t, k, v, f, ...)
  local old = rawget(t, k)
  rawset(t, k, v)
  local res = { pcall(f, ...) }
  rawset(t, k, old)
  if not res[1] then error(res[2], 0) end
  return unpack(res, 2)
end

-- Counters for tests (BCR1_LUARUN can read bcr_swing.n).
local T = rawget(_G, "bcr_swing") or {}
rawset(_G, "bcr_swing", T)
T.n = T.n or {}
local function count(k) T.n[k] = (T.n[k] or 0) + 1 end

local REEL_OUT_MAX = 200
local SWING_START_DELAY = 0.2      -- Rearmed 2: holding the facing direction this long while hanging starts a swing
local STOP_TIMER = 0.5             -- Rearmed 2: this long without left or right and the swing dies down

local function sign(x) if x > 0 then return 1 elseif x < 0 then return -1 end return 0 end

-- The pad this frame, with new presses: the game's own move input (stick and d-pad) and the arm button.
local function read_pad(self, ctrl)
  local mv = ctrl:get_input("move")
  local x, y = mv and mv.x or 0, mv and mv.y or 0
  local p = {
    x = x, y = y,
    up = y > 0.5, down = y < -0.5, left = x < -0.5, right = x > 0.5,
    arm = ctrl:get_input("rope_pressed") and true or false,
  }
  local was = rawget(self, "bcr_pad") or {}
  p.up_new, p.down_new = p.up and not was.up, p.down and not was.down
  p.left_new, p.right_new = p.left and not was.left, p.right and not was.right
  rawset(self, "bcr_pad", p)
  return p
end
-- When the claw has just caught: directions already held count as held, not new, except up (held up reels in, as in Rearmed 2).
local function prime_pad(self, ctrl)
  read_pad(self, ctrl)
  local p = rawget(self, "bcr_pad")
  if p then p.up = false end
end

-- The letting-out started by down: keeps going until the limit or the ground.
local function reel_out(self, state, dt)
  local rc = self._rope_control
  local cu = rc and rc._claw_unit
  local hang = state == "hanging"
  local function stop()
    if hang and cu then cu:stop("reel_in_loop") cu:play_at("reel_in_end", "sound") end
    rawset(self, "bcr_out", nil)
  end
  if not rawget(self, "bcr_out") then return end
  if not (rc and rc._connected) or rc._reel_in then stop() return end
  local pd = self._unit:player_data()
  local b = self._unit:base()
  local max = math.max(REEL_OUT_MAX, rawget(self, "bcr_len0") or 0)
  local speed = math.abs((hang and pd._REEL_IN_SPEED or pd._REEL_IN_SPEED_SWINGING) or 0)
  local len = math.min(max, (rc._rope_length or 0) + speed * (dt or 0))
  if b:ground_check(b._pos) then stop() return end
  rc._target_length = nil
  rc._rope_length = len
  if len >= max then stop() end
end
local function start_reel_out(self, state)
  local rc = self._rope_control
  if not (rc and rc._connected) or rawget(self, "bcr_out") then return end
  local max = math.max(REEL_OUT_MAX, rawget(self, "bcr_len0") or 0)
  if (rc._rope_length or 0) >= max then return end
  rc._reel_in = false
  rc._target_length = nil
  local cu = rc._claw_unit
  if state == "hanging" and cu then cu:play_at("reel_in", "sound") cu:play_at("reel_in_loop", "sound") end
  rawset(self, "bcr_out", true)
  count(state .. "_out")
end

-- Letting go while swinging, as Rearmed 2's PlayerSwinging:_check_release and _release_rope_connection grade it.
local function release_swing(self, b, pd)
  local rc = self._rope_control
  local face = (b._dir and b._dir < 0) and -1 or 1
  local dir = face                                -- Rearmed 2 launches the way the player faces (the way the swing goes, except while it dies down)
  local maxa = pd._MAX_SWING_ANGLE or 67.5
  local rel = dir * (self._angle or 0)            -- how far past the bottom on the side the player faces
  if rel < -60 then                               -- right at the far end behind: turn round and launch that way ("saved by wrap angle")
    dir = -dir rel = -rel
    b:flip_rotation()
  end
  local reeling = rc._reel_in
  local short = (rc._rope_length or 999) <= 25
  local fx, fz = 650, 540
  if short then fx, fz = 520, 550 end
  rc:disconnect()
  pd._air_friction = pd._AIR_FRICTION_JUMP
  local v, good = nil, false
  if reeling then
    v = Vector3(0, 0, 0)
  elseif rel > 25 then
    v = Vector3(fx * dir, 0, fz) good = true
  else
    local part = math.clamp((rel + maxa) / (maxa + 25), 0, 1)
    v = Vector3(part * fx * dir, 0, 0)
  end
  count(good and "release_good" or "release_part")
  b._dir = dir
  b._vel = v
  b:change_state("inair")
  if good then self:play_exit_anim() end
end

-- Swinging, as Rearmed 2's PlayerSwinging moves it (its _normal_swing, _damped_swing and _enter_swing, with its tweak values). The angle and
-- speed are worked out here; the game's own update then runs with no swing speed of its own, so it doesn't move or turn the swing, and does
-- the rest: putting the player on the rope, collisions, the animation, landing.
local SW_MAX, SW_PEAK, SW_CLAMP = 67.5, 600, 290  -- MAX_SWING_ANGLE, SWING_PEAK_ANGLE_SPEED, SWING_ANGLE_SPEED_CLAMP
local DAMP_OUT, DAMP_IN = 3, 1                    -- DAMP_FACTOR_BACK (swinging up, away from the bottom), DAMP_FACTOR_FORWARD
local ENTER_LERP = 0.6                            -- enter_angle_0_lerp_time
local function face_of(b) return (b._dir and b._dir < 0) and -1 or 1 end
local function drive_speed(face, ang)             -- the normal swing's speed: fastest at the bottom, slowing to almost nothing at the top
  return math.clamp(face * (5 + math.cos(ang * 90 / SW_MAX) * (SW_PEAK - 5)), -SW_CLAMP, SW_CLAMP)
end
local function flip_player(self, b, pd)           -- Rearmed 2's _flip_player, at the top of a swing
  b:flip_rotation()
  b._dir = -face_of(b)
  b:play_redirect("flip", true)
  pd._max_swing_pos = self._pos
  local cu = self._rope_control and self._rope_control._claw_unit
  if cu then cu:play("cable_swing_strain", "sound") end
end
local function swing_call(self, orig, b, pd, p, t, dt, ...)
  dt = dt or 0
  local rc = self._rope_control
  local ang, spd = self._angle or 0, self._angle_speed or 0
  local face = face_of(b)
  -- Dying down: after STOP_TIMER with no left or right; pressing a direction while swinging the way the player faces drives it again.
  if not rawget(self, "bcr_stopping") then
    if math.abs(p.x) < 0.2 then
      local st = rawget(self, "bcr_stop_t")
      if not st then rawset(self, "bcr_stop_t", t + STOP_TIMER)
      elseif st < t and not p.up and not p.down then
        rawset(self, "bcr_stopping", true) rawset(self, "bcr_stop", false) rawset(self, "bcr_stop_t", nil)
        count("damp_start")
      end
    else
      rawset(self, "bcr_stop_t", nil)
    end
  elseif math.abs(p.x) >= 0.2 and sign(spd) == face then
    rawset(self, "bcr_stopping", false) rawset(self, "bcr_stop", false)
  end
  local stopping = rawget(self, "bcr_stopping")
  local conx = rc and rc._connection_pos and rc._connection_pos.x or (b._pos and b._pos.x) or 0
  local enter_t = rawget(self, "bcr_enter_t")
  if enter_t then                                 -- starting from a still hang: ease from standing still to the normal swing
    local k = ((t - enter_t) / ENTER_LERP) ^ 2
    spd = math.lerp(spd, drive_speed(face, ang), math.min(k, 1))
    if k >= 1 then rawset(self, "bcr_enter_t", nil) end
    ang = ang + spd * dt
  elseif stopping or math.abs(ang) > SW_MAX + 0.5 then
    -- A pendulum: gravity, three times as strong while swinging up (so each swing is lower), and the same while still above the top of a
    -- normal swing after a catch from the side.
    local g = -982 * math.sin(ang) * dt
    local f = (stopping and sign(spd) == sign(ang)) and DAMP_OUT or DAMP_IN
    local ns = spd + f * g
    if stopping and spd ~= 0 and sign(ns) ~= sign(spd) and math.abs((b._pos.x or 0) - conx) < 150 then rawset(self, "bcr_stop", true) end
    spd = ns
    ang = ang + spd * dt
    if not stopping and math.abs(ang) <= SW_MAX and sign(spd) ~= 0 and sign(spd) ~= face then flip_player(self, b, pd) face = -face end
  else
    if math.abs(ang) > SW_MAX then ang = sign(ang) * SW_MAX end
    if ang * face >= SW_MAX then                  -- the top of the swing in the facing direction: turn round
      ang = face * SW_MAX
      flip_player(self, b, pd)
      face = -face
    end
    spd = drive_speed(face, ang)
    ang = ang + spd * dt
  end
  local a0 = self._angle or 0
  -- Reeled in all the way (the rope says so): hang when the swing passes the bottom.
  if self._reeled_in and a0 ~= 0 and sign(ang) ~= sign(a0) then
    count("reeled_hang")
    b:change_state("hanging")
    b:play_state("inair/con/swing_to_hang")
    return
  end
  -- Stopped near the bottom: hang still.
  if stopping and rawget(self, "bcr_stop") and math.abs((b._pos.x or 0) - conx) < 10 then
    count("damp_hang")
    b:change_state("hanging")
    self._angle = 0
    return
  end
  -- The game's update, standing still in the swing: it keeps the angle, does not turn the player round, and puts the player on the rope there.
  self._angle = ang
  self._angle_speed = 0
  self._kickstart = false
  self._start_anim_delay = nil
  local ua = self.update_anim
  local anim = function(s, ...)                   -- the animation follows the real speed; while dying down it plays backwards on the way back
    s._angle_speed = stopping and face * math.abs(spd) or spd
    local r = { ua(s, ...) }
    s._angle_speed = 0
    return unpack(r)
  end
  local res = { with_field(self, "update_anim", anim, orig, self, t, dt, ...) }
  if b._current_state_name == "swinging" then
    local after = self._angle_speed or 0
    if after ~= 0 then spd = after end            -- something in the update set a speed (a wall): keep it
    self._angle_speed = spd
    b._dir = face
  end
  return unpack(res)
end

-- The state's own update, with Rearmed 2's buttons translated into what it understands.
local function bcr2_update(self, orig, state, t, dt, ...)
  local ctrl = self._ctrl
  local pd = self._unit:player_data()
  if type(ctrl) ~= "table" or not pd then return orig(self, t, dt, ...) end
  local rc = self._rope_control
  local b = self._unit:base()
  if state == "onground" then                     -- a new catch: start afresh (held up counts, as in Rearmed 2)
    local id = rc and rc._connect_time
    if rawget(self, "bcr_con_id") ~= id then rawset(self, "bcr_con_id", id) prime_pad(self, ctrl) end
  end
  if rawget(self, "bcr_len0") == nil and rc then rawset(self, "bcr_len0", rc._rope_length or 0) end
  local p = read_pad(self, ctrl)
  count(state)
  pd.reel_in_btn_cue = false                      -- an arm press queued while the claw was still flying is not a reel-in here

  if state == "swinging" and p.arm and rc and rc._connected and not self._kickstart then
    -- Rearmed 2's _check_release: with up held, the arm button climbs where the arm is reeled in (hang, then climb), and on a weak swing (not
    -- yet 25 degrees past the bottom on the side the player faces) it does not let go at all.
    if p.up then
      if (rc._rope_length or 999) <= 25 then
        count("swing_climb")
        rawset(b, "bcr_force_climb", true)
        b:change_state("hanging")
        return
      end
      local rel = ((b._dir and b._dir < 0) and -1 or 1) * (self._angle or 0)
      if rel <= 25 and rel >= -60 then count("swing_up_hold") return swing_call(self, orig, b, pd, p, t, dt, ...) end
    end
    release_swing(self, b, pd)
    return
  end

  local reel_in = p.up_new and not p.down
  local pull_away, level = false, false
  if state == "onground" and rc and rc._rope_vect then
    local v = rc._rope_vect
    level = math.abs(v.z or 0) < 0.5
    if level and not reel_in then
      local toward = (p.right_new and v.x > 0) or (p.left_new and v.x < 0)
      local away = (p.right_new and v.x < 0) or (p.left_new and v.x > 0)
      if toward then                            -- reel in toward it (the game's reel-in, without its pull-first)
        if rc:init_reel_in() then self._reel_in = true end
        count("onground_toward")
      elseif away then                          -- pull it: the game's arm-button path, which pulls what can be pulled
        pull_away = true
        count("onground_away")
      end
    end
  end
  if reel_in then rawset(self, "bcr_out", nil) count(state .. "_in") end
  local dir_before = b and b._dir
  local hanging = state == "hanging"
  -- Hanging and reeled in, up held with the arm button climbs (Rearmed 2's hanging: the arm button with up, where the claw allows it).
  local climb_now = hanging and p.arm and p.up and self.can_climb and self:can_climb()
  if climb_now then count("hang_climb") end
  -- The game lets go on down (hanging and swinging): hanging, the arm button drops off that way; swinging lets go above, so it sees no down.
  local dk = (hanging or state == "swinging") and pd._dir_keys_pressed or nil
  local real_down = dk and dk.down
  if dk then dk.down = (hanging and p.arm and not climb_now) or nil end
  if p.arm then count(state .. "_release") end
  local was_reeling = rc and rc._reel_in
  local gi = ctrl.get_input
  local hide = function(c, name, ...)
    if name == "rope_pressed" then return reel_in or pull_away end
    if name == "move" then
      local v = gi(c, name, ...)
      if not v then return v end
      if state == "swinging" then return Vector3(0, v.y, v.z) end
      if hanging and v.y > 0.5 and not (p.up_new or climb_now) then return Vector3(v.x, 0, v.z) end   -- climbs only on a new press of up, or up with the arm button
      if state == "onground" and level then return Vector3(0, v.y, v.z) end           -- level: left and right are handled above
      return v
    end
    return gi(c, name, ...)
  end
  local res
  if state == "swinging" then
    res = { with_field(ctrl, "get_input", hide, swing_call, self, orig, b, pd, p, t, dt, ...) }
  else
    res = { with_field(ctrl, "get_input", hide, orig, self, t, dt, ...) }
  end
  if dk then dk.down = real_down end
  pd.reel_in_btn_cue = false
  local still = b and b._current_state_name == state
  if still and (hanging or state == "swinging") then
    if p.down_new and not p.up then start_reel_out(self, state) end
    reel_out(self, state, dt)
    if hanging then
      -- Rearmed 2: the opposite direction turns round (the game's own turn, in the update above); holding the direction the player faces for
      -- 0.2 s starts a swing forward.
      local side = (p.right and not p.left and 1) or (p.left and not p.right and -1) or 0
      local hold = rawget(self, "bcr_swing_hold") or 0
      if side ~= 0 and side == dir_before and side == b._dir and not p.up and not p.down and rc and rc._connected and not rc._reel_in then
        hold = hold + (dt or 0)
      else
        hold = 0
      end
      if hold > SWING_START_DELAY then
        hold = 0
        rawset(self, "bcr_out", nil)
        count("hang_swing")
        rawset(b, "bcr_forward_start", side)
        b:change_state("swinging")
      end
      rawset(self, "bcr_swing_hold", hold)
    end
  elseif still and state == "onground" and rc and rc._connected then
    if p.arm then
      rc:disconnect()
    elseif pull_away and rc._reel_in and not was_reeling then   -- nothing to pull: the game reeled in instead; Rearmed 2 lets go
      count("onground_away_letgo")
      rc:disconnect()
    end
  end
  return unpack(res)
end

local function wrap(C, method, state)
  local orig = C[method]
  if type(orig) ~= "function" then return end
  C[method] = function(self, t, dt, ...)
    if not bcr2() then return orig(self, t, dt, ...) end
    return bcr2_update(self, orig, state, t, dt, ...)
  end
end
local function state_patch(name, state, method)
  patch(name, function(C)
    wrap(C, method, state)
    local enter, exit = C.enter, C.exit
    C.enter = function(self, ...)
      for _, k in ipairs({ "bcr_out", "bcr_len0", "bcr_pad", "bcr_swing_hold", "bcr_stopping", "bcr_stop", "bcr_stop_t", "bcr_enter_t" }) do rawset(self, k, nil) end
      local prev = ...                            -- the state the player comes from
      local res = { enter(self, ...) }
      local ctrl = self._ctrl
      if type(ctrl) == "table" and ctrl.get_input then
        -- Only a new catch treats a held up as a press (reel in); going between swinging and hanging keeps it held, so it does not climb.
        if prev == "swinging" or prev == "hanging" then read_pad(self, ctrl) else prime_pad(self, ctrl) end
      end
      local b = self._unit and self._unit:base()
      local fwd = b and rawget(b, "bcr_forward_start")
      if b then rawset(b, "bcr_forward_start", nil) end
      if state == "hanging" and b and rawget(b, "bcr_force_climb") then   -- up and the arm button while swinging, reeled in: climb (Rearmed 2's force_climb)
        rawset(b, "bcr_force_climb", nil)
        self._angle = 0
        if self.can_climb and self:can_climb() then count("force_climb") self:init_climb() end
      end
      if state == "swinging" and bcr2() then
        -- Rearmed 2's swing never kickstarts (BCR1's backswing); from a still hang it eases forward from standing still (swing_call)
        self._kickstart = false
        self._start_kickstart_time = nil
        self._start_anim_delay = nil
        if prev == "hanging" then
          self._angle_speed = 0
          rawset(self, "bcr_enter_t", TimerManager:game():time())
          if fwd and b then b._dir = fwd end
          if b then b:play_state("inair/con/timeblend", true) end   -- the swing animation the game plays for a swing that starts from the air
        end
      end
      return unpack(res)
    end
    C.exit = function(self, ...)
      if rawget(self, "bcr_out") then
        local rc = self._rope_control
        local cu = rc and rc._claw_unit
        if state == "hanging" and cu then cu:stop("reel_in_loop") end
      end
      for _, k in ipairs({ "bcr_out", "bcr_len0", "bcr_stopping", "bcr_stop", "bcr_stop_t", "bcr_enter_t" }) do rawset(self, k, nil) end
      return exit(self, ...)
    end
  end)
end
state_patch("PlayerHanging", "hanging", "update_normal")
state_patch("PlayerSwinging", "swinging", "update_normal")
-- On the ground with the claw caught: up reels in, a press toward a level catch reels in and away pulls, the arm button lets go.
patch("PlayerOnGround", function(C) wrap(C, "update_con", "onground") end)

T.patched = (T.patched or 0) + patched
local all = true
for _, n in ipairs({ "PlayerHanging", "PlayerSwinging", "PlayerOnGround" }) do if not rawget(G(n) or {}, "bcr_swing") then all = false end end
T.done = all
return "swing:" .. patched .. (all and ":done" or "")
end)
return bcr_swing_install()
)LUA";

}  // namespace

const char* swing_lua_source() { return kSwingLua; }
