class_name Hiss
extends RefCounted
## The wind and the water, made on the spot. The old build never had a file for either: the
## mixer made them out of noise (native/src/audio/mixer.cpp, ProcLayer) and the bed said how loud
## (audio_engine.cpp's BedProc rows). This is the same two layers with the same numbers, so the
## quay laps and blows the way it did.
##
##   WATER: brown-ish noise (a leaky random walk), low-passed, under a slow swell of two sines at
##   rates that never line up, so the lapping never settles into a loop the ear can catch.
##   WIND: low-passed white noise under a slower gust swell.
##
## Sound plays it on one player of its own. Nothing here touches the sim or its draws: the noise
## is the client's own and seeded off the clock, same as the old one was.

enum Layer { WATER, WIND }

const RATE := 48000.0      # the old mixer's rate; every coefficient below is per sample at it
const RAMP := 0.08         # seconds a gain takes to get where it's told (setProceduralGain's ramp)
const WATER_LEAK := 0.997
const WATER_STEP := 0.015
const WATER_LP := 0.030
const WATER_RATES := [0.13, 0.047]
const WATER_TRIM := 5.0
const WIND_LP := 0.020
const WIND_RATES := [0.050, 0.021]
const WIND_TRIM := 6.0
const WATER_SWELL := [0.60, 0.40]
const WIND_GUST := [0.55, 0.45]

## A bed's share of each layer, by day and by night: audio_engine.cpp's kHarbourProcs and
## kInteriorProcs. Indoors you hear the wind through the walls and no water. Under the ward
## there's neither: the cave's loop and its drips are all of it, same as the old build.
const BEDS := {
	"harbour": [[0.50, 0.38], [0.22, 0.40]],
	"interior": [[0.0, 0.0], [0.05, 0.09]],
}

var gain := [0.0, 0.0]      # where each layer is now
var target := [0.0, 0.0]    # and where it's going
var trim := 1.0             # --hiss: the whole thing up or down, for setting it by ear
var wind := 1.0             # this player's own say on the wind on top of the weather's, for a check
## The weather's say on the wind (game/weather.gd, the old Weather::windGain): over 2 in a full blow,
## under 1 in a still fog. One for every player of it, set as the weather turns.
static var weather := 1.0

var _seed := 0x9E3779B9
var _brown := 0.0
var _water_lp := 0.0
var _wind_lp := 0.0
var _phase := [0.0, 0.0, 0.0, 0.0]   # water's two, wind's two


func _init(seed_from: int = 0) -> void:
	if seed_from != 0:
		_seed = seed_from & 0xFFFFFFFF
		if _seed == 0:
			_seed = 0x9E3779B9


## What the beds want of each layer, both of them while one fades into the next: a door is the
## water going under the rising creaks, not a cut. `share` is bed -> how far it's faded in, 0..1.
func want(share: Dictionary, day: float) -> void:
	var t := [0.0, 0.0]
	for bed: String in share:
		if not BEDS.has(bed):
			continue
		var rows: Array = BEDS[bed]
		for l in 2:
			t[l] += lerpf(float(rows[l][1]), float(rows[l][0]), day) * float(share[bed])
	t[Layer.WIND] *= wind * weather   # before the cap, so a blow through the walls is still one
	for l in 2:
		target[l] = minf(float(t[l]), 1.0)


func quiet() -> bool:
	return gain[0] <= 0.0 and gain[1] <= 0.0 and target[0] <= 0.0 and target[1] <= 0.0


## `frames` samples of both layers mixed, as a stereo buffer (the old mixer put them in the
## middle, the same on both sides). The swells are slow enough to be worked out once a buffer.
func fill(frames: int) -> PackedVector2Array:
	var out := PackedVector2Array()
	out.resize(frames)
	if frames <= 0:
		return out
	var step := [0.0, 0.0]
	for l in 2:
		step[l] = (float(target[l]) - float(gain[l])) / (RAMP * RATE)
	var span := frames / RATE
	for k in 4:
		var hz: float = WATER_RATES[k] if k < 2 else WIND_RATES[k - 2]
		_phase[k] = fmod(float(_phase[k]) + TAU * hz * span, TAU)
	var swell: float = WATER_SWELL[0] + WATER_SWELL[1] * sin(_phase[0]) * sin(_phase[1])
	var gust: float = WIND_GUST[0] + WIND_GUST[1] * sin(_phase[2]) * sin(_phase[3])
	var gw: float = gain[0]
	var gn: float = gain[1]
	var tw: float = target[0]
	var tn: float = target[1]
	var sw: float = step[0]
	var sn: float = step[1]
	var s := _seed
	var brown := _brown
	var wlp := _water_lp
	var nlp := _wind_lp
	var water_k: float = swell * WATER_TRIM * trim
	var wind_k: float = gust * WIND_TRIM * trim
	for f in frames:
		if sw != 0.0:
			gw += sw
			if (sw > 0.0 and gw >= tw) or (sw < 0.0 and gw <= tw):
				gw = tw
				sw = 0.0
		if sn != 0.0:
			gn += sn
			if (sn > 0.0 and gn >= tn) or (sn < 0.0 and gn <= tn):
				gn = tn
				sn = 0.0
		var v := 0.0
		if gw > 0.0:
			s ^= (s << 13) & 0xFFFFFFFF
			s ^= s >> 17
			s ^= (s << 5) & 0xFFFFFFFF
			brown = brown * WATER_LEAK + WATER_STEP * _signed(s)
			wlp += WATER_LP * (brown - wlp)
			v += wlp * water_k * gw
		if gn > 0.0:
			s ^= (s << 13) & 0xFFFFFFFF
			s ^= s >> 17
			s ^= (s << 5) & 0xFFFFFFFF
			nlp += WIND_LP * (_signed(s) - nlp)
			v += nlp * wind_k * gn
		out[f] = Vector2(v, v)
	gain[0] = gw
	gain[1] = gn
	_seed = s
	_brown = brown
	_water_lp = wlp
	_wind_lp = nlp
	return out


## The old mixer's noise(): the xorshift word read as a signed int, scaled to -1..1.
static func _signed(s: int) -> float:
	return float(s - 0x100000000 if s >= 0x80000000 else s) / 2147483648.0
