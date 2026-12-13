class_name Quiz
extends RefCounted
## Answer for yourself: the ward's ten questions, and the trade the answers add up to.
##
## The old build's quiz door (native/src/render/creation.cpp, CreationStep::Quiz, over
## sim::ChargenQuiz and tallyQuiz in native/src/sim/chargen_raws.cpp), read off the same raws:
## content/raws/chargen/questions.json. Every answer scores one of three childhoods -- the hand,
## the mudlark, the disciple -- and the verdict's the old rules to the letter:
##   the most-scored is the one you are; a tie goes to whichever the last answer scored, else the
##   first of the three in order;
##   pureAt (6) or more of it and it's that childhood's pure trade;
##   otherwise it's that childhood's trade with the next most-scored of the other two (a tie there
##   goes to the earlier one).
## The three answers show in a different order each question (the old fixed table of all six
## orders, cycled), so a column can't be marked down. Which answer it was is kept by the raws' own
## order.

const ORDERS := [[0, 1, 2], [1, 2, 0], [2, 0, 1], [0, 2, 1], [2, 1, 0], [1, 0, 2]]

var questions: Array = []        # [{prompt, answers: [{axis, text}]}]
var axes: Array = []             # [{code, name}] in A, B, C order
var verdicts: Dictionary = {}    # code -> {pure, withA ...}
var pure_at := 6


func _init() -> void:
	var file := Talk.raws().path_join("chargen/questions.json")
	if not FileAccess.file_exists(file):
		return
	var d: Variant = JSON.parse_string(FileAccess.get_file_as_string(file))
	if not d is Dictionary:
		return
	questions = (d as Dictionary).get("questions", [])
	axes = (d as Dictionary).get("axes", [])
	verdicts = (d as Dictionary).get("verdicts", {})
	pure_at = int(verdicts.get("pureAt", 6))


func loaded() -> bool:
	return not questions.is_empty() and axes.size() == 3


## The order question n's three answers show in, by their place in the raws.
static func order(n: int) -> Array:
	return ORDERS[posmod(n, ORDERS.size())]


## The childhood an answer scores: "A", "B" or "C".
func axis_of(n: int, answer: int) -> String:
	return String((questions[n]["answers"][answer] as Dictionary).get("axis", "A"))


## What the answers so far add up to: {counts: {A, B, C}, dominant, pure, calling}. Any number of
## answers, so a half-answered quiz can say where it's heading. Empty `calling` with none at all.
func tally(answers: Array) -> Dictionary:
	var counts := {}
	for a: Dictionary in axes:
		counts[String(a["code"])] = 0
	var last := ""
	for n in mini(answers.size(), questions.size()):
		last = axis_of(n, int(answers[n]))
		counts[last] = int(counts.get(last, 0)) + 1
	if answers.is_empty():
		return {"counts": counts, "dominant": "", "pure": false, "calling": ""}
	var best := -1
	var dominant := ""
	for a: Dictionary in axes:   # the first of the highest, A before B before C
		var c := int(counts[String(a["code"])])
		if c > best:
			best = c
			dominant = String(a["code"])
	if int(counts.get(last, -1)) == best:   # a tie goes to what the last answer scored
		dominant = last
	var row: Dictionary = verdicts.get(dominant, {})
	if best >= pure_at:
		return {"counts": counts, "dominant": dominant, "pure": true, "calling": String(row.get("pure", ""))}
	var second := ""
	var second_best := -1
	for a: Dictionary in axes:
		var code := String(a["code"])
		if code != dominant and int(counts[code]) > second_best:
			second_best = int(counts[code])
			second = code
	return {"counts": counts, "dominant": dominant, "pure": false, "calling": String(row.get("with" + second, ""))}


## The three childhoods and how many each has, the way the verdict card reads it.
func counts_line(counts: Dictionary) -> String:
	var parts: Array = []
	for a: Dictionary in axes:
		parts.append("%s %d" % [String(a["name"]).capitalize(), int(counts.get(String(a["code"]), 0))])
	return "     ".join(parts)
