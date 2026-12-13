class_name Weather
extends RefCounted
## The weather: clear, overcast, harbour fog or a wind, and how much of it. The old build's
## (native/src/render/lighting.cpp, weatherFor), worked out the same way off the same three numbers
## -- the run's seed, the calendar day and the clock -- so the fog rolls in on day three at the
## minute it did in the old window. Nothing else goes into it: no dice, no wall clock, nothing the
## sim keeps. It's a pure sum, so two runs at the same hour of the same day get the same sky.
##
## A day has two to four PERIODS, cut at drawn minutes. Each has one kind and one peak, and it eases
## in over its first hour and out over its last, so at a cut every kind is at nothing -- which is
## clear -- and a change of weather is never a jump. The periods run on through midnight. Fog's the
## dawn, dusk and night thing, overcast the day's, wind the afternoon's.
##
## What it does here is look and sound, the old build's ruling (D15: render-only). The fog closes
## the street in, overcast puts a lid on the sky, wind scours the air and blows harder in the wind
## bed (Hiss.weather, the old Weather::windGain). The street's lamps are left alone on purpose:
## the light on you is read off them (synty_scene's _light_on) and that goes to the sim's sight,
## so a guttering lamp would be the weather deciding who sees you. Nobody's sight, nobody's hours
## and no price knows the fog is there, same as before.
##
## --weather=fog (clear, overcast, fog, wind) pins one at full, all day, for a set of pictures.

enum Kind { CLEAR, OVERCAST, FOG, WIND }

const NAMES := ["clear", "overcast", "fog", "wind"]
## The run's seed, the old build's shipped one ("GRANADAD", session.hpp's worldSeed).
const SEED := 0x4752414E41444144
const DAY := 1440                # minutes
const JITTER := 60               # a cut lands within an hour of its even split
const RAMP := 60                 # minutes it takes to come in and to go
## The draws' salts, the old ones.
const SALT_COUNT := 1
const SALT_EDGE := 16
const SALT_KIND := 32
const SALT_PEAK := 48
## splitmix64's constants, as GDScript holds them (it has no unsigned ints, and a hex literal past
## the top of a signed one is read as the top). The sums wrap the way the old uint64s did.
const GOLDEN := -7046029254386353131    # 0x9E3779B97F4A7C15
const MIX_A := -4658895280553007687     # 0xBF58476D1CE4E5B9
const MIX_B := -7723592293110705685     # 0x94D049BB133111EB
const SALT_MUL := -3335678366873096957  # 0xD1B54A32D192ED03
const TILE := 0.9                       # the old fog's distances were in tiles


## x >> k as an unsigned shift.
static func _shr(x: int, k: int) -> int:
	return (x >> k) & ((1 << (64 - k)) - 1)


## x mod n with x read as unsigned.
static func _umod(x: int, n: int) -> int:
	if x >= 0:
		return x % n
	return ((_shr(x, 1) % n) * 2 + (x & 1)) % n


static func _splitmix(v: int) -> int:
	var x := v + GOLDEN
	x = (x ^ _shr(x, 30)) * MIX_A
	x = (x ^ _shr(x, 27)) * MIX_B
	return x ^ _shr(x, 31)


static func _draw(seed: int, day: int, salt: int) -> int:
	return _splitmix(seed + day * GOLDEN + salt * SALT_MUL)


## How many periods start in `day`: 2, 3 or 4.
static func periods(seed: int, day: int) -> int:
	return 2 + _umod(_draw(seed, day, SALT_COUNT), 3)


## The minute the day's `index`th cut falls at: the even split, an hour either way.
static func edge(seed: int, day: int, count: int, index: int) -> int:
	@warning_ignore("integer_division")
	var even := (DAY * (2 * index + 1)) / (2 * count)
	return even + _umod(_draw(seed, day, SALT_EDGE + index), 2 * JITTER + 1) - JITTER


## The kind a period gets, by the hour its middle sits in. Out of 100:
##                 clear  overcast  fog  wind
##   night  21-05    42      16      32    10
##   edges  05-09    34      18      38    10
##          17-21
##   day    09-17    48      22      12    18
static func kind_of(seed: int, day: int, index: int, mid: int) -> int:
	@warning_ignore("integer_division")
	var hour := ((mid % DAY) + DAY) % DAY / 60
	var clear := 48
	var overcast := 22
	var fog := 12
	if hour < 5 or hour >= 21:
		clear = 42
		overcast = 16
		fog = 32
	elif hour < 9 or hour >= 17:
		clear = 34
		overcast = 18
		fog = 38
	var roll := _umod(_draw(seed, day, SALT_KIND + index), 100)
	if roll < clear:
		return Kind.CLEAR
	if roll < clear + overcast:
		return Kind.OVERCAST
	if roll < clear + overcast + fog:
		return Kind.FOG
	return Kind.WIND


## How strong a period gets: 0.55 to 1. Nothing for a clear one.
static func peak_of(seed: int, day: int, index: int, kind: int) -> float:
	if kind == Kind.CLEAR:
		return 0.0
	return 0.55 + 0.45 * (float(_umod(_draw(seed, day, SALT_PEAK + index), 1000)) / 999.0)


## The period over `seconds` past midnight on `day`: {start, end (minutes from that midnight; a
## period that runs through midnight starts below 0 or ends past 1440), kind, peak}.
static func period_at(seed: int, day: int, seconds: int) -> Dictionary:
	@warning_ignore("integer_division")
	var minute := posmod(seconds, 86400) / 60
	var count := periods(seed, day)
	var from_day := day
	var index := 0
	var start := 0
	var end := 0
	var found := false
	for i in range(count - 1, -1, -1):
		var e := edge(seed, day, count, i)
		if e <= minute:
			found = true
			index = i
			start = e
			end = edge(seed, day, count, i + 1) if i + 1 < count \
					else DAY + edge(seed, day + 1, periods(seed, day + 1), 0)
			break
	if not found:   # before the first cut: yesterday's last, run on through midnight
		from_day = day - 1
		var y := periods(seed, from_day)
		index = y - 1
		start = edge(seed, from_day, y, index) - DAY
		end = edge(seed, day, count, 0)
	@warning_ignore("integer_division")
	var kind := kind_of(seed, from_day, index, (start + end) / 2)
	return {"start": start, "end": end, "kind": kind, "peak": peak_of(seed, from_day, index, kind)}


## The weather at `seconds` past midnight on `day`: {kind, amount 0..1}.
static func at(seed: int, day: int, seconds: int) -> Dictionary:
	var p := period_at(seed, day, seconds)
	if int(p["kind"]) == Kind.CLEAR:
		return {"kind": Kind.CLEAR, "amount": 0.0}
	var now := float(posmod(seconds, 86400)) / 60.0
	var start := float(p["start"])
	var end := float(p["end"])
	var ramp := minf(float(RAMP), maxf(1.0, (end - start) / 3.0))
	var envelope := smoothstep(start, start + ramp, now) * (1.0 - smoothstep(end - ramp, end, now))
	return {"kind": int(p["kind"]), "amount": clampf(float(p["peak"]) * envelope, 0.0, 1.0)}


## What the wind bed is multiplied by: 1 as it was made, over 2 in a full blow, under 1 in a still
## fog (Weather::windGain).
static func wind_gain(w: Dictionary) -> float:
	var i := float(w.get("amount", 0.0))
	match int(w.get("kind", Kind.CLEAR)):
		Kind.WIND:
			return 1.0 + 1.4 * i
		Kind.FOG:
			return 1.0 - 0.35 * i
		Kind.OVERCAST:
			return 1.0 + 0.15 * i
	return 1.0


## "fog" and so on back to a Kind, or -1.
static func kind_named(name: String) -> int:
	return NAMES.find(name.to_lower())


## What it's doing, in a few words, for the map's clock line. "" when it's clear or near enough.
static func words(w: Dictionary) -> String:
	var i := float(w.get("amount", 0.0))
	if i < 0.08:
		return ""
	var much := i >= 0.6
	match int(w.get("kind", Kind.CLEAR)):
		Kind.OVERCAST:
			return "a lid of cloud over everything" if much else "clouding over"
		Kind.FOG:
			return "harbour fog, thick" if much else "a fog coming off the water"
		Kind.WIND:
			return "blowing hard off the water" if much else "a wind getting up"
	return ""


## The weather where the scene is: its day, its hour, and --weather= if a set of pictures pinned
## one. Anything without a day or an hour gets the run's first noon.
static func now(scene: Object) -> Dictionary:
	var args: Variant = scene.get("_args") if scene != null else null
	if args is Dictionary and (args as Dictionary).has("weather"):
		var k := kind_named(String(args["weather"]))
		if k >= 0:
			return {"kind": k, "amount": 0.0 if k == Kind.CLEAR else 1.0}
	var run: Variant = scene.get("_run") if scene != null else null
	var day := int((run as Dictionary).get("day", 0)) if run is Dictionary else 0
	var hour: Variant = scene.get("_hour") if scene != null else null
	var h := float(hour) if hour != null and float(hour) >= 0.0 else 12.0
	return at(SEED, day, int(h * 3600.0))


## The sky the scene's just lit for the hour, with the weather put over it. Called at the end of
## the scene's _light, so whatever this changes starts from the clear hour every time and nothing
## builds up. Only out under the open sky: indoors the weather's only heard.
static func dress(scene: Object) -> void:
	var w := now(scene)
	Hiss.weather = wind_gain(w)
	var i := float(w["amount"])
	if i <= 0.0:
		return
	var env: Environment = scene.get("_env")
	var psm: ProceduralSkyMaterial = scene.get("_psm")
	var sun: DirectionalLight3D = scene.get("_sun")
	if env == null or psm == null:
		return
	var day := float(scene.call("_daylight")) if scene.has_method("_daylight") else 1.0
	var clear_density := maxf(env.fog_density, 0.0005)
	match int(w["kind"]):
		Kind.FOG:
			# milky by day, a cold grey-blue at night; at full the fog IS the sky
			var fog := Color(0.085, 0.100, 0.135).lerp(Color(0.70, 0.72, 0.74), day)
			env.fog_light_color = env.fog_light_color.lerp(fog, i)
			psm.sky_horizon_color = psm.sky_horizon_color.lerp(fog, i)
			psm.ground_horizon_color = psm.ground_horizon_color.lerp(fog, i)
			psm.ground_bottom_color = psm.ground_bottom_color.lerp(fog * 0.8, i)
			psm.sky_top_color = psm.sky_top_color.lerp(fog, 0.85 * i)
			env.fog_sky_affect = lerpf(env.fog_sky_affect, 1.0, i)
			env.fog_sun_scatter = lerpf(env.fog_sun_scatter, 0.0, i)
			# eight tiles by day, six and a half at night, at full -- put in as density, so half a fog
			# is half the fog and not a tenth of it
			var full := (6.5 + 1.5 * day) * TILE
			env.fog_density = clear_density + (1.0 / full - clear_density) * i
			env.ambient_light_energy *= lerpf(1.0, 0.92 + 0.12 * (1.0 - day), i)
			if sun != null:
				sun.light_energy *= 1.0 - 0.55 * i   # the sun's somewhere up there, not on you
		Kind.OVERCAST:
			# one cool grey between the top and the edge, the dusk's colour mostly gone under it
			var mid := psm.sky_top_color.lerp(psm.sky_horizon_color, 0.55)
			var flat := Color(mid.r * 0.93 * 0.94, mid.g * 0.955 * 0.94, mid.b * 0.94)
			psm.sky_top_color = psm.sky_top_color.lerp(flat, i)
			psm.sky_horizon_color = psm.sky_horizon_color.lerp(flat, 0.75 * i)
			psm.ground_horizon_color = psm.ground_horizon_color.lerp(flat, 0.75 * i)
			var amb := env.ambient_light_color
			env.ambient_light_color = amb.lerp(Color(amb.r * 0.86, amb.g * 0.90, amb.b * 0.97), i)
			var hor := psm.sky_horizon_color
			env.fog_light_color = env.fog_light_color.lerp((hor * 0.75).lerp(hor, 0.5), i)
			env.fog_density = clear_density * (1.0 + 0.25 * i)
			env.fog_sun_scatter = lerpf(env.fog_sun_scatter, 0.0, i)
			if sun != null:
				sun.light_energy *= 1.0 - 0.6 * i   # no hard shadows under a lid
		Kind.WIND:
			# the air scoured a bit clearer, the top a touch deeper; mostly it's heard
			env.fog_density = clear_density / (1.0 + 0.3 * i)
			psm.sky_top_color = psm.sky_top_color * (1.0 - 0.06 * i)
