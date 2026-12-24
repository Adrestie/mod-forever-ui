-- Character creation, rebuilt after camelot's Blizzard_CharacterCreate and
-- Blizzard_CharacterCustomize: step 1 picks race, class and body; step 2 customizes and names.
-- Data and decisions stay with the 3.3.5 client: our buttons click its hidden buttons
-- (CharacterRace_OnClick, CharacterClass_OnClick, SetCharacterGender) and we re-read after
-- CharacterChangeFixup. Mode 1 (unpatched client): settings show their name only and cycle
-- through CharacterCustomization_Left / _Right; mode 2 adds numbers, swatches and lists.

local G = ForeverUIGlue
local L = G.L
local frame = CharacterCreateFrame

-- The client's CharacterCreate_OnShow stops at the first error (a race it does not know, say),
-- and the handlers hooked after it would not run: our screen would stay half laid out. It is
-- run protected, before any hook; its error is still shown, once per message, a frame later.
do
	local clientOnShow = CharacterCreate:GetScript("OnShow")
	if clientOnShow then
		local shown, pending = {}, nil
		local reporter = CreateFrame("Frame")
		reporter:Hide()
		reporter:SetScript("OnUpdate", function(self)
			self:Hide()
			local message = pending
			pending = nil
			if message then error(message, 0) end
		end)
		CharacterCreate:SetScript("OnShow", function(...)
			local ok, message = pcall(clientOnShow, ...)
			if not ok and not shown[tostring(message)] then
				shown[tostring(message)] = true
				pending = message
				reporter:Show()
			end
		end)
	end
end

-- Creation only (ForeverUIGlueCreation.xml): camelot's scale while this screen is shown; first
-- of the screen's OnShow handlers, so the others run at that scale
if G.CREATION_ONLY then
	G.OnlyWhileShown(CharacterCreate)
end

-- Room for 64 races (races-64; 30 playable on 23/12/2026 with the four peoples 44 to 51, the client's
-- CharacterCreateEnumerateRaces stops at « Too many races! » past MAX_RACES), as CoA_Common.lua makes room
-- for its classes: the client's
-- CharacterCreate.lua lists the races when the screen shows (CharacterCreate_OnShow), never
-- before, on MAX_RACES buttons of its own. The missing ones are made from its template, under
-- its own; a higher MAX_RACES set by another module is left as is. With 10 races the client
-- hides the extra buttons (CharacterCreateEnumerateRaces), so nothing changes on screen.
local RACE_BUTTONS = 64
if CharacterCreateRaceButton1 and (MAX_RACES or 0) < RACE_BUTTONS then
	local parent = CharacterCreateRaceButton1:GetParent()
	for i = 2, RACE_BUTTONS do
		if not _G["CharacterCreateRaceButton" .. i] then
			local b = CreateFrame("CheckButton", "CharacterCreateRaceButton" .. i, parent, "CharacterCreateRaceButtonTemplate")
			b:SetID(i)
			-- below the previous one, as the client's own (CharacterCreate.xml)
			b:SetPoint("TOPLEFT", _G["CharacterCreateRaceButton" .. (i - 1)], "BOTTOMLEFT", 0, -21)
			b:Hide()
		end
	end
	MAX_RACES = RACE_BUTTONS
end

-- The client's SetCharacterRace and SetCharacterClass append "|n|n" to GetFlavorText, which
-- gives nil for a race or class without a description yet: an empty text instead, as
-- CoA_Common.lua does (the function kept is still called)
do
	local flavorText = GetFlavorText
	function GetFlavorText(tagname, sex)
		return flavorText(tagname, sex) or ""
	end
end

-- Strings missing from 3.3.5 come from G.L (ForeverUIGlueTextes); faction names are the
-- client's (ALLIANCE, HORDE from GlueStrings)
local TEXT = {
	CUSTOMIZE = L.GLUECHARACTERCREATE_CUSTOMIZE,
	FINISH = L.GLUECHARACTERCREATE_FINISH,
	RACIAL_TRAITS = L.GLUECHARACTERCREATE_RACIAL_TRAITS,
	FACTION = { Alliance = ALLIANCE, Horde = HORDE },
	LORE = {
		Alliance = L.GLUECHARACTERCREATE_LORE_ALLIANCE,
		Horde = L.GLUECHARACTERCREATE_LORE_HORDE,
	},
	-- the client's « Homme » / « Femme » (GlueStrings MALE, FEMALE) rather than « Corps 1 / 2 »
	BODY = { [SEX_MALE] = MALE or L.GLUECHARACTERCREATE_BODY_1, [SEX_FEMALE] = FEMALE or L.GLUECHARACTERCREATE_BODY_2 },
	RANDOMIZE_APPEARANCE = L.GLUECHARACTERCREATE_RANDOMIZE_APPEARANCE,
	RESET_CAMERA = L.GLUECHARACTERCREATE_RESET_CAMERA,
	ROTATE_LEFT = L.GLUECHARACTERCREATE_ROTATE_LEFT,
	ROTATE_RIGHT = L.GLUECHARACTERCREATE_ROTATE_RIGHT,
	ZOOM_IN = L.GLUECHARACTERCREATE_ZOOM_IN,
	ZOOM_OUT = L.GLUECHARACTERCREATE_ZOOM_OUT,
	HIDE_EQUIPMENT = L.GLUECHARACTERCREATE_HIDE_EQUIPMENT,
	SHOW_EQUIPMENT = L.GLUECHARACTERCREATE_SHOW_EQUIPMENT,
	CHARACTER_FORM = L.GLUECHARACTERCREATE_CHARACTER_FORM,
	FORM_VISAGE = L.GLUECHARACTERCREATE_FORM_VISAGE,
}

-- Opens GlueTooltip on owner with one anchor only. GlueTooltip_SetOwner adds its point to the ones
-- the tooltip already has (the XML's BOTTOMLEFT, earlier owners'), which stretched it to the screen's
-- edge (Maitre, 23/12/2026 03:16); the client's function stays as it is.
local function showTip(owner, text, myPoint, ownerPoint, x, y)
	GlueTooltip:ClearAllPoints()
	GlueTooltip:SetPoint(myPoint, owner, ownerPoint, x, y)
	for _, part in ipairs({ "TextRight1", "TextLeft2", "TextRight2" }) do
		local line = _G["GlueTooltip" .. part]
		if line then line:Hide() end
	end
	GlueTooltip_SetText(text, nil, 1.0, 1.0, 1.0)
	GlueTooltip:Show()
end

local ART = "Interface\\ForeverUI\\charactercreate\\"
-- Race icon file names, keyed by the ChrRaces fileString in upper case: the 10 races of 3.3.5
-- (camelot's icons) and the modern ones a server may add (Midnight's icons). Any other race
-- gets the neutral icon.
local RACE_FILE = {
	HUMAN = "human", ORC = "orc", DWARF = "dwarf", NIGHTELF = "nightelf", SCOURGE = "undead",
	TAUREN = "tauren", GNOME = "gnome", TROLL = "troll", BLOODELF = "bloodelf", DRAENEI = "draenei",
	GOBLIN = "goblin", WORGEN = "worgen", PANDAREN = "pandaren", NIGHTBORNE = "nightborne",
	HIGHMOUNTAINTAUREN = "highmountain", VOIDELF = "voidelf", LIGHTFORGEDDRAENEI = "lightforged",
	DARKIRONDWARF = "darkirondwarf", MAGHARORC = "magharorc", KULTIRAN = "kultiran",
	ZANDALARITROLL = "zandalari", VULPERA = "vulpera", MECHAGNOME = "mechagnome",
	DRACTHYR = "dracthyr", EARTHENDWARF = "earthen", HARRONIR = "haranir",
}
local NEUTRAL_RACE = "neutral"
-- The client's CharacterCreate.lua reads RACE_ICON_TCOORDS[<RACE>_<SEX>] for every race it
-- lists and fails on a race it does not know: a race without an entry gets the whole texture
-- (only the client's hidden icons use it). Entries already set, or set later, are kept.
if RACE_ICON_TCOORDS and not getmetatable(RACE_ICON_TCOORDS) then
	setmetatable(RACE_ICON_TCOORDS, { __index = function() return { 0, 1, 0, 1 } end })
end

-- Backgrounds of the races the client has no scene for. GlueParent.lua's SetBackgroundModel
-- (creation and character list) loads Interface\Glues\Models\UI_<name>\UI_<name>.m2 and reads
-- GlueAmbienceTracks, CharModelFogInfo, CharModelGlowInfo and RaceLights under <NAME>;
-- PlayGlueAmbience(nil) raises "Usage" and the rest of CharacterCreate_OnShow is lost. A race
-- without an ambience of its own takes the scene of a close race (the client has scenes for
-- Human, Orc, Dwarf, NightElf, Scourge, Tauren, BloodElf, Draenei: gnomes and trolls use
-- Dwarf and Orc), any other one its faction's. A close race of the other faction than the
-- race's real one (read in the game) gives way to the faction's scene: Alliance Human, Horde
-- Orc. The tables only answer for names they lack: their own entries win
-- (CharModelGlowInfo.GOBLIN, set by another archive, stays).
-- Vulpera: Horde in the data since 23/12/2026 00:00; if a server puts it in the Alliance, the
-- faction rule gives it the Human scene at creation and once creation was seen.
local SCENE_OF = {
	GOBLIN = "Orc", MAGHARORC = "Orc", TROLL = "Orc", ZANDALARITROLL = "Orc", VULPERA = "Orc",
	WORGEN = "Human", KULTIRAN = "Human",
	VOIDELF = "BloodElf", NIGHTBORNE = "BloodElf",
	LIGHTFORGEDDRAENEI = "Draenei",
	DARKIRONDWARF = "Dwarf", EARTHENDWARF = "Dwarf", EARTHEN = "Dwarf",
	GNOME = "Dwarf", MECHAGNOME = "Dwarf",
	HIGHMOUNTAINTAUREN = "Tauren",
	HARRONIR = "NightElf", HARANIR = "NightElf",
}
local SCENE_FACTION = {
	Human = "Alliance", Dwarf = "Alliance", NightElf = "Alliance", Draenei = "Alliance",
	Orc = "Horde", Scourge = "Horde", Tauren = "Horde", BloodElf = "Horde",
}
local FACTION_SCENE = { Alliance = "Human", Horde = "Orc" }
-- real faction of each race file (upper case), noted at creation (readRaces): GetAvailableRaces
-- needs the creation screen's character, GetFactionForRace(position) only the race list. A file of
-- both factions (Pandaren, EarthenDwarf, Harronir, Dracthyr: races 44 to 51) is noted "both": its
-- faction is the chosen race's at creation, and at the list its close race's scene, else Human
local raceFaction = {}
local function hasScene(name)
	return GlueAmbienceTracks and rawget(GlueAmbienceTracks, string.upper(name)) ~= nil
end
-- the scene for a name without one: its close race, else the faction of the race chosen at
-- creation or of the character chosen in the list (Pandaren, Dracthyr and unknown races), else Human
-- (in a block: the main chunk is near Lua 5.1's 200 locals)
local sceneFor
do
	-- faction of the races of both factions by race number (even Alliance, odd Horde), for the
	-- character list: GetCharacterInfo gives their file only, which both share; the number comes from
	-- wxl-forever-ui (ForeverUI_GetCharacterRace), without it the list keeps the close race or Human
	local FACTION_OF_RACE = {
		[44] = "Alliance", [45] = "Horde", [46] = "Alliance", [47] = "Horde",
		[48] = "Alliance", [49] = "Horde", [50] = "Alliance", [51] = "Horde",
	}
	local function listFaction()
		if not (ForeverUI_GetCharacterRace and CharacterSelect and CharacterSelect:IsShown()) then
			return nil
		end
		local index = CharacterSelect.selectedIndex
		return index and FACTION_OF_RACE[ForeverUI_GetCharacterRace(index) or 0]
	end
function sceneFor(name)
	local key = string.upper(name or "")
	local close = SCENE_OF[key]
	-- at creation the scene is the selected race's
	local faction = raceFaction[key]
	if faction == "both" then
		faction = nil
	end
	-- in the character list the selected character's own faction
	faction = listFaction() or faction
	if CharacterCreate:IsShown() and GetSelectedRace and GetFactionForRace then
		local _, selected = GetFactionForRace(GetSelectedRace())
		faction = FACTION_SCENE[selected or ""] and selected or faction
	end
	if close and (not faction or SCENE_FACTION[close] == faction) then
		return close
	end
	return FACTION_SCENE[faction or ""] or "Human"
end
end
for _, t in ipairs({ GlueAmbienceTracks, CharModelFogInfo, RaceLights }) do
	if type(t) == "table" and not getmetatable(t) then
		setmetatable(t, { __index = function(self, key)
			if type(key) ~= "string" or hasScene(key) then
				return nil
			end
			return rawget(self, string.upper(sceneFor(key)))
		end })
	end
end
-- The decors of the modern game (Maitre, 23/12/2026), raw, in patch-ForeverUI-decors.MPQ under our own
-- names (decors/build_decors.py; wxl-modern-m2 reads them, wxl-db2 names their textures): at creation
-- one decor per faction (ChrRaces CreateScreenFileDataID), at selection the race's own
-- (SelectScreenFileDataID). The tables keep the race's sound, fog and lights.
local DECORS = "Interface\\Glues\\Models\\ForeverUI\\"
-- (the Pandaren's own creation decor of Midnight is not used: creation shows the faction's decor for every
-- race, coordinator 23/12/2026, and the framing table knows only those two)
local CREATE_DECOR = { Alliance = "ui_alliance", Horde = "ui_horde" }
-- the list's decors (checked 23/12/2026); false: the list keeps its scenes
local SELECT_DECOR_ON = true
local SELECT_DECOR = SELECT_DECOR_ON and {
	HUMAN = "ui_human", ORC = "ui_orc", DWARF = "ui_dwarf", NIGHTELF = "ui_nightelf", SCOURGE = "ui_scourge",
	TAUREN = "ui_tauren", GNOME = "ui_gnome", TROLL = "ui_troll", GOBLIN = "ui_goblin", BLOODELF = "ui_bloodelf",
	DRAENEI = "ui_draenei", WORGEN = "ui_worgen", PANDAREN = "ui_pandaren", NIGHTBORNE = "ui_nightborneelf",
	HIGHMOUNTAINTAUREN = "ui_highmountaintauren", VOIDELF = "ui_voidelf", LIGHTFORGEDDRAENEI = "ui_lightforgeddraenei",
	ZANDALARITROLL = "ui_zandalari", KULTIRAN = "ui_kultiran", DARKIRONDWARF = "ui_darkirondwarf",
	VULPERA = "ui_vulpera", MAGHARORC = "ui_orcclan", MECHAGNOME = "ui_mechagnome", DRACTHYR = "ui_dracthyr",
	EARTHEN = "ui_earthen", EARTHENDWARF = "ui_earthen", HARANIR = "ui_haranir", HARRONIR = "ui_haranir",
} or {}
local function decorPath(stem)
	return DECORS .. "ForeverUI_" .. stem .. "\\ForeverUI_" .. stem .. ".m2"
end
-- the decor for a scene name, or nil: creation by the chosen race's faction, selection by race
local function decorFor(setter, name)
	local key = string.upper(name)
	if setter == "SetCharSelectBackground" then
		return SELECT_DECOR[key] and decorPath(SELECT_DECOR[key]), SELECT_DECOR[key]
	end
	if CREATE_DECOR[key] then
		return decorPath(CREATE_DECOR[key])
	end
	local faction = raceFaction[key]
	if CharacterCreate:IsShown() and GetSelectedRace and GetFactionForRace then
		local _, selected = GetFactionForRace(GetSelectedRace())
		faction = selected or faction
	end
	return CREATE_DECOR[faction or ""] and decorPath(CREATE_DECOR[faction])
end
-- the scene's model, in place of one the client does not have
for _, setter in ipairs({ "SetCharCustomizeBackground", "SetCharSelectBackground" }) do
	local set = _G[setter]
	if set then
		_G[setter] = function(path, ...)
			local name = type(path) == "string" and string.match(path, "UI_([%w_]+)%.[mM]2$")
			if name then
				local decor, stem = decorFor(setter, name)
				-- the extension tells apart list decors that share one camera (ui_goblin, ui_worgen)
				if setter == "SetCharSelectBackground" and ForeverUI_SetDecor then
					ForeverUI_SetDecor(stem)
				end
				if decor then
					path = decor
				elseif not hasScene(name) then
					local scene = sceneFor(name)
					path = "Interface\\Glues\\Models\\UI_" .. scene .. "\\UI_" .. scene .. ".m2"
				end
			end
			return set(path, ...)
		end
	end
end
-- camelot: classLayoutIndices. Classes the server adds (Conquest of Azeroth's) come after these,
-- in the client's order.
local CLASS_ORDER = {
	WARRIOR = 1, HUNTER = 2, MAGE = 3, ROGUE = 4, PRIEST = 5, WARLOCK = 6,
	PALADIN = 7, DRUID = 8, SHAMAN = 9, DEATHKNIGHT = 12,
}
-- Class icons of the classes a server adds: Conquest of Azeroth's round icons (its atlas
-- class-round-<token>, SharedXML\AtlasInfo.lua: left, right, top, bottom on the 1024 x 512
-- texture its patch-CoA-Common.MPQ puts in the client). A class without one, or a client
-- without the texture, gets the neutral icon.
local ROUND_CLASSES = "Interface\\Glues\\CharacterCreate\\UI-CharacterCreate-Classes-Round"
local ROUND_TCOORDS = {
	BARBARIAN    = { 0,     0.125, 0,    0.25 }, DEMONHUNTER  = { 0.5,   0.625, 0,    0.25 },
	FLESHWARDEN  = { 0.75,  0.875, 0,    0.25 }, CHRONOMANCER = { 0.125, 0.25,  0,    0.25 },
	WITCHDOCTOR  = { 0.75,  0.875, 0.75, 1    }, WITCHHUNTER  = { 0.875, 1,     0.75, 1    },
	STORMBRINGER = { 0,     0.125, 0.75, 1    }, GUARDIAN     = { 0.875, 1,     0,    0.25 },
	MONK         = { 0.375, 0.5,   0.25, 0.5  }, SONOFARUGAL  = { 0.625, 0.75,  0.5,  0.75 },
	RANGER       = { 0.125, 0.25,  0.5,  0.75 }, PROPHET      = { 0.875, 1,     0.25, 0.5  },
	PYROMANCER   = { 0,     0.125, 0.5,  0.75 }, CULTIST      = { 0.25,  0.375, 0,    0.25 },
	NECROMANCER  = { 0.5,   0.625, 0.25, 0.5  }, SUNCLERIC    = { 0.125, 0.25,  0.75, 1    },
	TINKER       = { 0.25,  0.375, 0.75, 1    }, REAPER       = { 0.25,  0.375, 0.5,  0.75 },
	WILDWALKER   = { 0.625, 0.75,  0.75, 1    }, STARCALLER   = { 0.875, 1,     0.5,  0.75 },
	SPIRITMAGE   = { 0.75,  0.875, 0.5,  0.75 },
}
-- UpdateBackgroundOverlays: class alpha first, else faction
local BACKGROUND_ALPHA = { className = { DEATHKNIGHT = 0.8 }, faction = { Horde = 0.6 } }

local state = { mode = 1, races = {}, classes = {}, fade = nil }

-- IsEnabled returns 1 or nil in 3.3.5
local function active(b)
	local e = b:IsEnabled()
	return e and e ~= 0
end

local function sex()
	return (GetSelectedSex() == SEX_FEMALE) and "female" or "male"
end

-- ------------------------------------------------------------ Root

local root = CreateFrame("Frame", "ForeverUICharacterCreate", frame)
root:SetAllPoints(frame)

-- ------------------------------------------------------------ Vignettes

-- Vignette texture on root; points: anchors shared with root; flip: mirror it
local function vignette(name, points, width, height, flip)
	local t = root:CreateTexture(nil, "BACKGROUND")
	local e = G.PlaceAtlas(t, name)
	if flip then
		t:SetTexCoord(e[3], e[2], e[4], e[5])
	end
	for _, p in ipairs(points) do
		t:SetPoint(p, root, p)
	end
	if width then t:SetWidth(width) end
	if height then t:SetHeight(height) end
	return t
end

-- BGTex: top, left, right, bottom
local backgrounds = {
	vignette("charactercreate-vignette-top", { "TOPLEFT", "TOPRIGHT" }, nil, 451),
	vignette("charactercreate-vignette-sides", { "TOPLEFT", "BOTTOMLEFT" }, 703),
	vignette("charactercreate-vignette-sides", { "TOPRIGHT", "BOTTOMRIGHT" }, 703, nil, true),
	vignette("charactercreate-vignette-bottom", { "BOTTOMLEFT", "BOTTOMRIGHT" }, nil, 577),
}
local backgroundBottom = backgrounds[4]
local wideVignettes = {
	vignette("charactercreate-vignette-sides-widescreen", { "TOPLEFT", "BOTTOMLEFT" }, 89),
	vignette("charactercreate-vignette-sides-widescreen", { "TOPRIGHT", "BOTTOMRIGHT" }, 89, nil, true),
}
-- Black outside the frame (LeftBlackBar, RightBlackBar)
local blackBars = {}
for i, side in ipairs({ { "TOPRIGHT", "TOPLEFT", "BOTTOMRIGHT", "BOTTOMLEFT" }, { "TOPLEFT", "TOPRIGHT", "BOTTOMLEFT", "BOTTOMRIGHT" } }) do
	local t = root:CreateTexture(nil, "BACKGROUND")
	t:SetTexture(0, 0, 0)
	t:SetPoint(side[1], root, side[2])
	t:SetPoint(side[3], root, side[4])
	blackBars[i] = t
end

-- Shows the black bars and the widescreen vignettes for the current screen shape
local function placeEdges()
	local strip = G.STRIP or 0
	for _, t in ipairs(blackBars) do
		t:SetWidth(math.max(strip, 1))
		G.SetShown(t, strip > 0)
	end
	local wide = (GetScreenWidth() / GetScreenHeight()) - 16 / 9 > 0.001
	for _, t in ipairs(wideVignettes) do
		G.SetShown(t, wide)
	end
end
-- After a resolution change, the black bars and wide vignettes follow the new usable area
-- (ForeverUIGlue.lua)
G.onScale[#G.onScale + 1] = placeEdges

-- ------------------------------------------------------------ Round button

-- RingedMaskedButtonTemplate: icon (baked into its round mask by tools/bake_creation.py),
-- veil for disabled buttons, ring, selection glow, and hover in ADD at 0.5.
-- size: button size; ring, glow: their sizes; veil: veil alpha
local function roundButton(parent, size, ring, glow, veil)
	local b = CreateFrame("Button", nil, parent)
	b:SetWidth(size)
	b:SetHeight(size)
	b.icon = b:CreateTexture(nil, "ARTWORK")
	b.icon:SetAllPoints(b)
	b.veil = b:CreateTexture(nil, "ARTWORK")
	b.veil:SetAllPoints(b.icon)
	b.veil:SetVertexColor(0, 0, 0)
	b.veil:SetAlpha(veil)
	b.ring = b:CreateTexture(nil, "OVERLAY")
	G.PlaceAtlas(b.ring, "character-create-icon-frame")
	b.ring:SetWidth(ring)
	b.ring:SetHeight(ring)
	b.glow = b:CreateTexture(nil, "OVERLAY")
	G.PlaceAtlas(b.glow, "character-create-icon-selectedglow")
	b.glow:SetWidth(glow)
	b.glow:SetHeight(glow)
	b.hover = b:CreateTexture(nil, "HIGHLIGHT")
	b.hover:SetBlendMode("ADD")
	b.hover:SetAlpha(0.5)
	local function place(dx, dy)
		b.icon:ClearAllPoints()
		b.icon:SetPoint("TOPLEFT", b, "TOPLEFT", dx, dy)
		b.icon:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", dx, dy)
		b.ring:ClearAllPoints()
		b.ring:SetPoint("CENTER", b, "CENTER", dx, dy)
		b.glow:ClearAllPoints()
		b.glow:SetPoint("CENTER", b, "CENTER", dx, dy)
	end
	place(0, 0)
	-- New side, ring and glow keeping their proportion to it
	local base = { size = size, ring = ring, glow = glow }
	function b:Resize(side)
		if self.side == side then return end
		self.side = side
		local k = side / base.size
		self:SetWidth(side)
		self:SetHeight(side)
		self.ring:SetWidth(base.ring * k)
		self.ring:SetHeight(base.ring * k)
		self.glow:SetWidth(base.glow * k)
		self.glow:SetHeight(base.glow * k)
	end
	b:SetScript("OnMouseDown", function(self)
		if active(self) then place(1, -1) end
	end)
	b:SetScript("OnMouseUp", function() place(0, 0) end)
	-- SetChecked, SetEnabledState, UpdateHighlightTexture
	function b:State(selected, allowed)
		self.selected = selected
		G.SetShown(self.glow, selected)
		if allowed then self:Enable() else self:Disable() end
		self.icon:SetDesaturated(not allowed)
		G.SetShown(self.veil, not allowed)
		self.hover:ClearAllPoints()
		if selected then
			G.PlaceAtlas(self.hover, "character-create-icon-selectedglow")
			self.hover:SetAllPoints(self.glow)
		else
			G.PlaceAtlas(self.hover, "character-create-icon-frame")
			self.hover:SetAllPoints(self.ring)
		end
	end
	return b
end

-- Icon of a round button: a baked file (flipped for the Horde)
local function applyFileIcon(b, file, flip)
	for _, t in ipairs({ b.icon, b.veil }) do
		t:SetTexture(file)
		if flip then
			t:SetTexCoord(1, 0, 0, 1)
		else
			t:SetTexCoord(0, 1, 0, 1)
		end
	end
end

-- ------------------------------------------------------------ Heavybronze frame

-- Adds a heavybronze border, corner brackets and tiled background to f; returns a resize
-- function. brackets: { atlas, point } pairs; margin: background inset (default 10)
local function bronzeFrame(f, brackets, margin)
	margin = margin or 10
	local background = f:CreateTexture(nil, "BACKGROUND")
	background:SetPoint("TOPLEFT", f, "TOPLEFT", margin, -margin)
	background:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -margin, margin)
	local edge = G.StretchedAtlas(f, "heavybronze-frame-basic", "BORDER")
	edge.rect:SetAllPoints(f)
	for _, e in ipairs(brackets) do
		local t = f:CreateTexture(nil, "BORDER")
		G.PlaceAtlas(t, e[1], true)
		t:SetPoint(e[2], f, e[2])
	end
	return function(width, height)
		f:SetWidth(width)
		f:SetHeight(height)
		G.Tile(background, "heavybronze-frame-background", width - 2 * margin, height - 2 * margin)
	end
end

-- ------------------------------------------------------------ Navigation buttons

local function navButton(name, direction)
	local b = G.CreateThreeSliceButton(name, root, 250, 66, "128-RedButton",
		{ "GameFontNormalOutline22", "GameFontHighlightOutline22", "GameFontDisableOutline22" })
	b.direction = direction
	return b
end

-- Arrow size: character select's Back arrow, larger than camelot's 8 x 13, which is too small
-- on a short screen
local ARROW_W, ARROW_H = 11, 16

-- UpdateText: the arrow is in the text (camelot: CreateAtlasMarkup), so both arrows are drawn
-- alike and centered with their word
local function setNavText(b, text)
	local forward = (b.direction == "forward")
	local grayed = active(b) and "" or "-disable"
	local e = G.atlas["common-icon-" .. (forward and "forward" or "back") .. "arrow" .. grayed]
	local arrow = "|T" .. e[1] .. ":" .. ARROW_H .. ":" .. ARROW_W .. "|t"
	b:SetText(forward and (text .. "  " .. arrow) or (arrow .. "  " .. text))
	local fs = b:GetFontString()
	fs:ClearAllPoints()
	fs:SetPoint("CENTER", b, "CENTER")
end

local backButton = navButton("ForeverUICharacterCreateBackButton", "backward")
backButton:SetPoint("BOTTOMLEFT", root, "BOTTOMLEFT", 46, 28)
local forwardButton = navButton("ForeverUICharacterCreateForwardButton", "forward")
forwardButton:SetPoint("BOTTOMRIGHT", root, "BOTTOMRIGHT", -46, 28)

-- ------------------------------------------------------------ Race and class

local raceClass = CreateFrame("Frame", nil, root)
raceClass:SetAllPoints(root)

-- A faction column: banner, emblem, name and a holder for the race buttons. Deviation: the flag
-- is a little wider than camelot's 168 (Maitre, 23/12/2026: « élargir très légèrement »), its
-- atlas stretched in width only; the emblem keeps its size.
local FLAG_W = 180
local function column(faction)
	local f = CreateFrame("Frame", nil, raceClass)
	f:SetWidth(FLAG_W)
	f:SetHeight(794)
	local key = string.lower(faction)
	-- the flag's atlas is cut (top 237, bottom 440): its middle grows with the faction's races.
	-- It lies on a frame of its own, under the emblem: scaled as a whole for two columns of
	-- races, so its point and border keep their shape.
	f.flag = CreateFrame("Frame", nil, f)
	f.flag:SetFrameLevel(f:GetFrameLevel())
	f.flag:SetWidth(FLAG_W)
	f.flag:SetHeight(1)
	f.flag:SetPoint("TOP", f, "TOP")
	f.banner = G.StretchedAtlas(f.flag, "charactercreate-factionflag-" .. key, "BACKGROUND")
	f.banner.rect:SetWidth(FLAG_W)
	f.banner.rect:SetHeight(794)
	f.banner.rect:SetPoint("TOP", f.flag, "TOP")
	local over = CreateFrame("Frame", nil, f)
	over:SetFrameLevel(f:GetFrameLevel() + 1)
	over:SetAllPoints(f)
	local logo = over:CreateTexture(nil, "ARTWORK")
	G.PlaceAtlas(logo, "charactercreate-icon-" .. key, true)
	logo:SetPoint("TOP", f, "TOP")
	local name = over:CreateFontString(nil, "ARTWORK")
	name:SetFontObject(G.Font("GameFontNormalLarge2"))
	name:SetPoint("TOP", logo, "BOTTOM", 0, 10)
	name:SetText(string.upper(TEXT.FACTION[faction]))
	f.races = CreateFrame("Frame", nil, f)
	f.races:SetFrameLevel(f:GetFrameLevel() + 2)
	f.races:SetWidth(79)
	f.races:SetHeight(1)
	f.races:SetPoint("TOP", name, "BOTTOM", 0, -10)
	f.buttons = {}
	return f
end

local alliance = column("Alliance")
alliance:SetPoint("TOPLEFT", raceClass, "TOPLEFT", 3, 0)
local horde = column("Horde")
horde:SetPoint("TOPLEFT", alliance, "TOPRIGHT", 20, 0)
local COLUMNS = { Alliance = alliance, Horde = horde }
local selectRace, refresh

-- Picks race id: the client's button when it has one (CharacterRace_OnClick), else the same
-- steps by the game's functions, for races beyond the client's buttons
selectRace = function(id, allowed)
	local client = _G["CharacterCreateRaceButton" .. id]
	if client then
		client:Click()
		return
	end
	if not allowed or GetSelectedRace() == id then
		return
	end
	PlaySound("gsCharacterCreationClass")
	SetSelectedRace(id)
	-- the client's functions walk their own buttons and may stop on the missing one: each step
	-- is run on its own so the next ones still run
	pcall(SetCharacterRace, id)
	SetSelectedSex(GetSelectedSex())
	SetCharacterCreateFacing(-15)
	pcall(CharacterCreateEnumerateClasses, GetAvailableClasses())
	local _, _, classIndex = GetSelectedClass()
	if PAID_SERVICE_TYPE then
		classIndex = PaidChange_GetCurrentClassIndex()
	end
	pcall(SetCharacterClass, classIndex)
	pcall(CharacterCreate_UpdateHairCustomization)
	pcall(CharacterChangeFixup)
	refresh()
end

-- Race button i of a column, created on first use; it clicks the client's button
local function raceButton(col, i)
	local b = col.buttons[i]
	if not b then
		b = roundButton(col.races, 79, 86, 116, 0.5)
		b:SetScript("OnClick", function(self)
			selectRace(self.index, self.allowed)
		end)
		col.buttons[i] = b
	end
	return b
end

-- SpaceToFitVerticalLayoutFrame: gap of 18, or less if the column does not fit 20 above
-- Back. Deviation for servers with more races (no fixed count): beyond 6 races in a faction,
-- both factions take two columns (Maitre, 23/12/2026): each sub-race faces its people of
-- origin, on its right, when both are there and of the same faction (the faction always comes
-- from GetFactionForRace); the other races follow two by two in the game's order, the last one
-- centered. Both columns fit within the flag's border (FLAG_W: two buttons of 64, 8 apart); a
-- wider flag would reach the class frame at 1366x768. FLAG_SCALE would scale it as a whole.
local RACE_SIZE, RACE_MIN_GAP = 79, 4
local PAIR_SIZE, PAIR_GAP, FLAG_SCALE = 64, 8, 1
-- sub-race (ClientFileString, upper case) -> its people of origin
local ORIGIN_OF = {
	KULTIRAN = "HUMAN", DARKIRONDWARF = "DWARF", VOIDELF = "NIGHTELF", MECHAGNOME = "GNOME",
	LIGHTFORGEDDRAENEI = "DRAENEI", MAGHARORC = "ORC", HIGHMOUNTAINTAUREN = "TAUREN",
	ZANDALARITROLL = "TROLL", NIGHTBORNE = "BLOODELF", VULPERA = "GOBLIN",
}
-- peoples of both factions without origin (races 44 to 51): below the others, two by two in the
-- game's order (Pandaren and Earthen, then Haranir and Dracthyr), so that the others keep the place
-- Maitre validated with 11 races per faction (coordinator, 23/12/2026)
-- rows of a faction's buttons: { left, right } or { center }, button numbers in game order
-- (in a block: the main chunk is near Lua 5.1's 200 locals)
local raceRows
do
local LATER_PEOPLE = { PANDAREN = true, EARTHENDWARF = true, HARRONIR = true, DRACTHYR = true }
function raceRows(files, n, two)
	local rows = {}
	if not two then
		for i = 1, n do
			rows[i] = { i }
		end
		return rows
	end
	local at, used, alone = {}, {}, {}
	for i = 1, n do
		at[files[i]] = at[files[i]] or i
	end
	for i = 1, n do
		local origin = ORIGIN_OF[files[i]]
		if not (origin and at[origin]) then
			local sub
			for s, o in pairs(ORIGIN_OF) do
				if o == files[i] and at[s] and not used[at[s]] and (not sub or at[s] < sub) then
					sub = at[s]
				end
			end
			if sub then
				rows[#rows + 1] = { i, sub }
				used[i], used[sub] = true, true
			end
		end
	end
	local later = {}
	for i = 1, n do
		if not used[i] then
			local list = LATER_PEOPLE[files[i]] and later or alone
			list[#list + 1] = i
		end
	end
	for _, list in ipairs({ alone, later }) do
		for k = 1, #list, 2 do
			rows[#rows + 1] = list[k + 1] and { list[k], list[k + 1] } or { list[k] }
		end
	end
	return rows
end
end
local function arrangeRaces(col, n, two)
	local rows = raceRows(col.files or {}, n, two)
	local count = #rows
	local scale = two and FLAG_SCALE or 1
	local gap, size = 18, two and PAIR_SIZE or RACE_SIZE
	local top, backButtonTop = col.races:GetTop(), backButton:GetTop()
	local room = (top and backButtonTop) and (top - backButtonTop - 20) or nil
	if room and count > 0 then
		local rest = room - count * size
		if rest < gap * count then
			gap = math.max(RACE_MIN_GAP, math.floor(rest / count))
		end
		size = math.min(size, (room - (count - 1) * gap) / count)
	end
	col:SetWidth(FLAG_W * scale)
	col.flag:SetScale(scale)
	-- camelot's flag (794) holds 6 races 18 apart with its point below them: the same point
	-- under the last row when there are more
	local colTop, racesTop = col:GetTop(), col.races:GetTop()
	if colTop and racesTop then
		local below = colTop - racesTop
		local tail = 794 - (below + 6 * RACE_SIZE + 5 * 18)
		local height = (count > 0) and (count * size + (count - 1) * gap) or 0
		local h = math.max(794, (below + height + tail * scale) / scale)
		-- half a row more below the last button (Maitre, 24/12/2026), less where the visible
		-- point (22 transparent texels above the rect's bottom) would come within 8 of Back's top
		local more = size / 2
		if backButtonTop then
			local point = colTop - (h - 22) * scale
			more = math.min(more, point - backButtonTop - 8)
		end
		col.banner.rect:SetHeight(h + math.max(0, more) / scale)
	end
	for r, row in ipairs(rows) do
		for k, i in ipairs(row) do
			local b = col.buttons[i]
			b:Resize(size)
			local x = (#row == 1) and 0 or ((k == 1) and -1 or 1) * (size + PAIR_GAP) / 2
			b:ClearAllPoints()
			b:SetPoint("TOP", col.races, "TOP", x, -(r - 1) * (size + gap))
		end
	end
end

-- Body types
local body = CreateFrame("Frame", nil, raceClass)
-- Deliberately shifted right (camelot: centered) so tall characters' heads stay visible
local BODY_OFFSET = 250
body:SetPoint("TOP", raceClass, "TOP", BODY_OFFSET, 0)
local sizeBody = bronzeFrame(body, { { "heavybronze-horz-cornerbracket-tr", "TOPRIGHT" }, { "heavybronze-horz-cornerbracket-tl", "TOPLEFT" } })
-- HorizontalLayoutFrame: 25 + 55 + 22 + 55 = 157 -> 180; 20 + 55 + 20 = 95
sizeBody(math.max(180, 25 + 55 + 22 + 55), math.max(90, 20 + 55 + 20))
local bodyButtons = {}
for i, sexId in ipairs({ SEX_MALE, SEX_FEMALE }) do
	local b = roundButton(body, 55, 60, 80, 0.75)
	b:SetPoint("TOPLEFT", body, "TOPLEFT", 25 + (i - 1) * (55 + 22), -20)
	-- BlackBG: 56 x 56, black, round
	local black = b:CreateTexture(nil, "BACKGROUND")
	G.PlaceAtlas(black, "character-create-icon-mask")
	black:SetVertexColor(0, 0, 0)
	black:SetWidth(56)
	black:SetHeight(56)
	black:SetPoint("CENTER", b, "CENTER")
	b.sex = sexId
	b:SetScript("OnClick", function(self)
		if self.sex == SEX_MALE then
			CharacterCreateGenderButtonMale:Click()
		else
			CharacterCreateGenderButtonFemale:Click()
		end
	end)
	-- ANCHOR_BOTTOMRIGHT (10, 0) from RingedFrameWithTooltipTemplate
	b:SetScript("OnEnter", function(self)
		showTip(self, TEXT.BODY[self.sex], "TOPLEFT", "BOTTOMRIGHT", 10, 0)
	end)
	b:SetScript("OnLeave", function() GlueTooltip:Hide() end)
	bodyButtons[i] = b
end

-- Classes
local classes = CreateFrame("Frame", nil, raceClass)
classes:SetFrameLevel(raceClass:GetFrameLevel() + 4)
classes:SetPoint("BOTTOM", raceClass, "BOTTOM")
local sizeClasses = bronzeFrame(classes, { { "heavybronze-horz-cornerbracket-br", "BOTTOMRIGHT" }, { "heavybronze-horz-cornerbracket-bl", "BOTTOMLEFT" } })
sizeClasses(900, 140)
local classButtons = {}

-- Class button i, created on first use; it clicks the client's button
local function classButton(i)
	local b = classButtons[i]
	if not b then
		b = roundButton(classes, 66, 73, 103, 0.75)
		b.name = b:CreateFontString(nil, "OVERLAY")
		-- a font before any text (3.3.5: "Font not set"); arrangeClasses picks the size that fits
		b.name:SetFontObject(G.Font("GameFontNormalMed2"))
		b.name:SetWidth(85)
		b.name:SetHeight(48)
		b.name:SetJustifyH("CENTER")
		b.name:SetJustifyV("MIDDLE")
		b.name:SetPoint("TOP", b, "BOTTOM", 2, 3)
		b:SetScript("OnClick", function(self)
			local client = _G["CharacterCreateClassButton" .. self.index]
			if client then client:Click() end
		end)
		classButtons[i] = b
	end
	return b
end

-- Fonts tried for a class name, largest first, until its widest line fits the button's pitch
local NAME_FONTS = {
	{ "GameFontNormalMed2", "GameFontDisableMed2" }, { "GameFontNormal", "GameFontDisable" },
	{ "GameFontNormalSmall", "GameFontDisableSmall" }, { "GameFontNormalTiny", "GameFontDisableTiny" },
}
-- Measures names on a never-constrained string
local nameMeasure = classes:CreateFontString(nil, "OVERLAY")
nameMeasure:SetAlpha(0)

-- Width of the widest line of text in font
local function widest(text, font)
	nameMeasure:SetFontObject(G.Font(font))
	local w = 0
	for line in string.gmatch(text, "[^\n]+") do
		nameMeasure:SetText(line)
		w = math.max(w, nameMeasure:GetStringWidth() or 0)
	end
	return w
end

-- A class name on two lines at most, split at the space that makes its widest line the
-- narrowest ("Chevalier / de la mort"); a single word stays whole
local function splitName(name)
	name = name or ""
	local best, bestWidth = name, widest(name, NAME_FONTS[1][1])
	local start = 1
	while true do
		local at = string.find(name, " ", start, true)
		if not at then
			break
		end
		local text = string.sub(name, 1, at - 1) .. "\n" .. string.sub(name, at + 1)
		local w = widest(text, NAME_FONTS[1][1])
		if w < bestWidth then
			best, bestWidth = text, w
		end
		start = at + 1
	end
	return best
end

-- Font index (NAME_FONTS) for a name in a box of width: the largest that fits, else the smallest
local function nameFont(text, width)
	for k, f in ipairs(NAME_FONTS) do
		if widest(text, f[1]) <= width then
			return k
		end
	end
	return #NAME_FONTS
end

-- camelot: UpdateClassButtons; n: number of classes. camelot fits its 9 classes on one row of
-- 66 buttons 30 apart; a server may add classes (Conquest of Azeroth: 31 in all). Deviation:
-- two rows at most, buttons and gaps shrunk just enough for the widest row to fit the room from
-- 10 right of the Horde column to 10 left of Customize, names on two lines in the largest font
-- that fits the button's pitch. The bar is centred in that room.
local CLASS_ICON, CLASS_GAP, CLASS_MIN_ICON, CLASS_MIN_GAP, NAME_GAP, CLASS_MARGIN = 66, 30, 36, 10, 50, 20
-- Inner edges of the bronze drawn by heavybronze-frame-basic (1:1), from the frame's top and
-- bottom: the rows are centred between these, not in the Frame
local BRONZE_TOP, BRONZE_BOTTOM = 16, 14
-- the ring (character-create-icon-frame, opaque to its edge) is 73 for a 66 icon
local RING_OVER = (73 - 66) / 2 / 66
-- from the ring's bottom to the name, and from a row's lowest name to the next row's ring
local NAME_TOP, ROW_GAP = 2, 8
local function classLayout(n, room)
	-- one row at camelot's sizes when it fits, as camelot
	if n * CLASS_ICON + (n - 1) * CLASS_GAP + 2 * CLASS_MARGIN <= room then
		return 1, n, CLASS_ICON, CLASS_GAP
	end
	local rows = (n > 1) and 2 or 1
	local step = math.ceil(n / rows)
	for icon = CLASS_ICON, CLASS_MIN_ICON, -2 do
		local gap = (step > 1) and (room - 2 * CLASS_MARGIN - step * icon) / (step - 1) or CLASS_GAP
		if gap >= CLASS_MIN_GAP then
			return rows, step, icon, math.min(CLASS_GAP, math.floor(gap))
		end
	end
	return rows, step, CLASS_MIN_ICON, CLASS_MIN_GAP
end

local function arrangeClasses(n)
	-- AvailableSpace: from 10 right of the Horde column (3 + FLAG_W + 20 + FLAG_W from the left
	-- edge) to 10 left of Customize
	local left = 3 + FLAG_W + 20 + FLAG_W + 10
	local room = 900
	local edge, right = root:GetLeft(), forwardButton:GetLeft()
	if edge and right then
		room = (right - 10) - (edge + left)
	end
	local rows, step, icon, gap = classLayout(n, room)
	local buttonHeight = icon + NAME_GAP
	local rowLine = step * icon + (step - 1) * gap
	-- Deliberate deviation: camelot's 900 fits its 9 classes with a 33 margin on each side;
	-- the 3.3.5 row (10 classes) keeps that margin and the frame grows to fit
	local margin = (900 - (9 * CLASS_ICON + 8 * CLASS_GAP)) / 2
	if rows > 1 or rowLine + 2 * margin > room then
		margin = CLASS_MARGIN
	end
	local width = math.max(rows == 1 and 900 or 0, rowLine + 2 * margin)
	-- names: the largest font in which every name fits the pitch
	local pitch = icon + gap - 4
	local font = 1
	for i = 1, n do
		font = math.max(font, nameFont(classButtons[i].label or "", pitch))
	end
	-- real height of each name (1 or 2 lines) in that font, and of each row: ring, icon, name
	local over = icon * RING_OVER
	local nameHeight, rowHeight = {}, {}
	nameMeasure:SetFontObject(G.Font(NAME_FONTS[font][1]))
	for i = 1, n do
		nameMeasure:SetText(classButtons[i].label or "")
		nameHeight[i] = nameMeasure:GetStringHeight() or 0
		local row = math.floor((i - 1) / step) + 1
		rowHeight[row] = math.max(rowHeight[row] or 0, 2 * over + icon + NAME_TOP + nameHeight[i])
	end
	local content = (rows - 1) * ROW_GAP
	for r = 1, rows do
		content = content + (rowHeight[r] or 0)
	end
	local height = (rows == 1) and 140 or (rows * buttonHeight + 28)
	height = math.max(height, content + BRONZE_TOP + BRONZE_BOTTOM + 16)
	sizeClasses(width, height)
	classes:ClearAllPoints()
	if edge and right and width <= room + 0.5 then
		classes:SetPoint("BOTTOMLEFT", raceClass, "BOTTOMLEFT", left + (room - width) / 2, 0)
	else
		classes:SetPoint("BOTTOM", raceClass, "BOTTOM")
	end
	-- the same room above the first ring as below the last row's lowest name, inside the bronze
	local y = BRONZE_TOP + (height - BRONZE_TOP - BRONZE_BOTTOM - content) / 2
	local rowTop = {}
	for r = 1, rows do
		rowTop[r] = y + over
		y = y + (rowHeight[r] or 0) + ROW_GAP
	end
	for i = 1, n do
		local b = classButtons[i]
		b:Resize(icon)
		b.name:SetWidth(pitch)
		b.name:SetHeight(nameHeight[i])
		b.name:SetJustifyV("TOP")
		b.name:SetFontObject(G.Font(NAME_FONTS[font][b.allowed and 1 or 2]))
		b.name:ClearAllPoints()
		b.name:SetPoint("TOP", b, "BOTTOM", 2, -(over + NAME_TOP))
		local col, row = (i - 1) % step, math.floor((i - 1) / step)
		-- each row centred on the frame's axis, a shorter last row too
		local inRow = math.min(step, n - row * step)
		local x0 = (width - (inRow * icon + (inRow - 1) * gap)) / 2
		b:ClearAllPoints()
		b:SetPoint("TOPLEFT", classes, "TOPLEFT", x0 + col * (icon + gap), -rowTop[row + 1])
	end
	return rows, step, icon, gap, font
end
ForeverUIGlue.CharacterCreateClassLayout = classLayout

-- ------------------------------------------------------------ Detail boxes

-- A detail box (faction, race or class) with a portrait and scrolling text;
-- index: position in the right column
local function frameBox(name, index)
	local f = CreateFrame("Frame", name, root)
	f:SetFrameLevel(root:GetFrameLevel() + 4)
	f:EnableMouse(true)
	f:SetPoint("TOPRIGHT", root, "TOPRIGHT", 0, -40 - (index - 1) * (260 + 10))
	local resize = bronzeFrame(f, { { "heavybronze-vert-cornerbracket-tr", "TOPRIGHT" }, { "heavybronze-vert-cornerbracket-br", "BOTTOMRIGHT" } })
	resize(390, 260)

	-- PortraitContainer (frameLevel 400)
	local p = CreateFrame("Frame", nil, f)
	p:SetFrameLevel(400)
	p:SetWidth(1)
	p:SetHeight(1)
	p:SetPoint("TOPLEFT", f, "TOPLEFT", -25, 5)
	-- portrait under its ring: both in OVERLAY left their order to chance, and the gold ring of the
	-- class box went missing (Maitre, 23/12/2026 03:16)
	f.portrait = p:CreateTexture(nil, "ARTWORK")
	f.portrait:SetWidth(62)
	f.portrait:SetHeight(62)
	f.portrait:SetPoint("TOPLEFT", p, "TOPLEFT", -5, 7)
	local ring = p:CreateTexture(nil, "OVERLAY")
	f.ring = ring
	G.PlaceAtlas(ring, "character-create-icon-circle-frame")
	ring:SetWidth(64)
	ring:SetHeight(64)
	ring:SetPoint("CENTER", f.portrait, "CENTER")

	-- ScrollBox and its content (VerticalLayoutFrame, spacing 10)
	local zone = CreateFrame("ScrollFrame", nil, f)
	zone:SetPoint("TOPLEFT", f, "TOPLEFT", 44, -14)
	zone:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -35, 15)
	local content = CreateFrame("Frame", nil, zone)
	content:SetWidth(310)
	content:SetHeight(1)
	zone:SetScrollChild(content)
	f.zone, f.content, f.rows = zone, content, {}

	local bar = G.MinimalBar(f, name .. "ScrollBar")
	bar:SetPoint("TOP", f, "TOPRIGHT", -25.5, -14 - 16)
	bar:SetPoint("BOTTOM", f, "BOTTOMRIGHT", -25.5, 15 + 16)
	bar.step = 50
	-- The bar shows only when needed; without it the zone extends to the bar's right edge
	-- (-25.5 + 4 = -21.5), and so does the text (see populate)
	bar.hideIfUnneeded = true
	bar.onVisibility = function(hasBar)
		zone:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", hasBar and -35 or -21.5, 15)
	end
	bar.onScroll = function(position)
		zone:SetVerticalScroll(position)
	end
	zone:EnableMouseWheel(true)
	zone:SetScript("OnMouseWheel", function(_, direction)
		bar:MoveTo(bar.position - direction * 50 * 2)
	end)
	f.bar = bar
	return f
end

-- Text width: 310 with the bar; without it, up to the bar's right edge (44 + 324.5 = 368.5),
-- like the zone
local TEXT_W, TEXT_W_NO_BAR, VIEW_H = 310, 324.5, 260 - 14 - 15

-- Fills a detail box; rows: { "space" } | { "title", text } | { "text", text }
local function populate(f, rows)
	for _, fs in ipairs(f.rows) do
		fs:Hide()
	end
	-- One pass at a given width; returns the content height
	local function layout(width)
		local y, n = 0, 0
		for i, l in ipairs(rows) do
			if i > 1 then
				y = y + 10
			end
			if l[1] == "space" then
				y = y + 14
			else
				n = n + 1
				local fs = f.rows[n]
				if not fs then
					fs = f.content:CreateFontString(nil, "ARTWORK")
					fs:SetJustifyH("LEFT")
					f.rows[n] = fs
				end
				fs:SetWidth(width)
				if l[1] == "title" then
					fs:SetFontObject(G.Font("GameFontNormalLarge2"))
					fs:SetTextColor(1, 1, 1)
				else
					fs:SetFontObject(G.Font("GameFontNormalLarge"))
					fs:SetTextColor(1, 0.82, 0)
				end
				fs:SetText(l[2] or "")
				fs:ClearAllPoints()
				fs:SetPoint("TOPLEFT", f.content, "TOPLEFT", 0, -y)
				fs:Show()
				y = y + fs:GetHeight()
			end
		end
		f.content:SetWidth(width)
		return y
	end
	-- Without the bar first; if the text overflows, with it (narrower text still overflows,
	-- so the bar stays)
	local y = layout(TEXT_W_NO_BAR)
	if y > VIEW_H then
		y = layout(TEXT_W)
	end
	f.content:SetHeight(math.max(1, y))
	f.bar:Configure(y, VIEW_H, 0)
	f.zone:SetVerticalScroll(0)
end

local factionFrameBox = frameBox("ForeverUICharacterCreateFactionDetails", 1)
local raceFrameBox = frameBox("ForeverUICharacterCreateRaceDetails", 2)
local classFrameBox = frameBox("ForeverUICharacterCreateClassDetails", 3)
local FRAME_BOXES = { factionFrameBox, raceFrameBox, classFrameBox }

-- ------------------------------------------------------------ Icons

-- Race icon file: kind "bouton" or "portrait"; a race without an icon gets the neutral one
local function raceIcon(kind, file)
	local name = RACE_FILE[file]
	if not name then
		return ART .. kind .. "-raceicon128-" .. NEUTRAL_RACE
	end
	return ART .. kind .. "-raceicon128-" .. name .. "-" .. sex()
end

-- Class icon of a round button: camelot's for the 3.3.5 classes, Conquest of Azeroth's round
-- one for the classes it adds, else the neutral one (never an empty, black button)
local function classIcon(b, file)
	if CLASS_ORDER[file] then
		applyFileIcon(b, ART .. "bouton-classicon-" .. string.lower(file))
		return
	end
	local c = ROUND_TCOORDS[file]
	if c and b.icon:SetTexture(ROUND_CLASSES) then
		for _, t in ipairs({ b.icon, b.veil }) do
			t:SetTexture(ROUND_CLASSES)
			t:SetTexCoord(c[1], c[2], c[3], c[4])
		end
		return
	end
	applyFileIcon(b, ART .. "bouton-classicon-neutral")
end

-- Portrait of the class detail box: SetPortraitToClassIcon (UI-Classes-Circles and
-- CLASS_ICON_TCOORDS) for the 3.3.5 classes, the round icon or the neutral one for the others
local function classPortrait(t, file)
	local c = ROUND_TCOORDS[file]
	if CLASS_ORDER[file] and CLASS_ICON_TCOORDS[file] then
		t:SetTexture("Interface\\TargetingFrame\\UI-Classes-Circles")
		c = CLASS_ICON_TCOORDS[file]
	elseif not (c and t:SetTexture(ROUND_CLASSES)) then
		t:SetTexture(ART .. "portrait-classicon-neutral")
		c = { 0, 1, 0, 1 }
	end
	t:SetTexCoord(c[1], c[2], c[3], c[4])
end

-- Conquest of Azeroth's class menu (CoA_ClassMenu.lua) shows itself each time the client lists
-- the classes; our bar replaces it, so it is hidden while our screen is. Its function is never
-- replaced: only its panel is hidden after it has run. Without our screen it shows as before.
local function hideServerClassMenu()
	local menu = _G.CoAClassMenuFrame
	if not menu then
		return
	end
	if not menu.foreverUIHooked then
		menu.foreverUIHooked = true
		G.Hook(menu, "OnShow", function(self)
			if root:IsVisible() then
				self:Hide()
			end
		end)
	end
	menu:Hide()
end
-- hooked at once when Conquest of Azeroth's glue is loaded (before ours)
hideServerClassMenu()

-- ------------------------------------------------------------ Reading the client

-- Races from GetAvailableRaces, indexed like the client's race buttons
local function readRaces()
	local t = { GetAvailableRaces() }
	local races = {}
	for i = 1, #t, 3 do
		local n = (i + 2) / 3
		local client = _G["CharacterCreateRaceButton" .. n]
		local _, faction = GetFactionForRace(n)
		if t[i + 1] and faction then
			local file = string.upper(t[i + 1])
			local known = raceFaction[file]
			raceFaction[file] = (known and known ~= faction) and "both" or faction
		end
		races[n] = {
			index = n, name = t[i], file = string.upper(t[i + 1] or ""), faction = faction,
			-- beyond the client's buttons: the availability GetAvailableRaces gives
			allowed = (client and client.enable and active(client)) or (not client and t[i + 2] == 1),
		}
	end
	return races
end

-- Classes from GetAvailableClasses, in camelot order
local function readClasses()
	local t = { GetAvailableClasses() }
	local list = {}
	for i = 1, #t, 3 do
		local n = (i + 2) / 3
		local client = _G["CharacterCreateClassButton" .. n]
		table.insert(list, {
			index = n, name = t[i], file = string.upper(t[i + 1] or ""),
			allowed = client and client.enable and active(client),
		})
	end
	-- camelot's order, then the classes the server adds in the client's order
	table.sort(list, function(a, b)
		return (CLASS_ORDER[a.file] or 100 + a.index) < (CLASS_ORDER[b.file] or 100 + b.index)
	end)
	return list
end

-- Mirrors the client's selection on our buttons, detail boxes and backgrounds
refresh = function()
	if not CharacterCreate:IsShown() then
		return
	end
	local raceChoice = GetSelectedRace()
	local _, classFile, classChoice = GetSelectedClass()
	local sexChoice = GetSelectedSex()
	local races = readRaces()

	-- Races per faction, in client order
	local count = { Alliance = 0, Horde = 0 }
	local selectedRace
	for _, r in ipairs(races) do
		local col = COLUMNS[r.faction]
		if col then
			count[r.faction] = count[r.faction] + 1
			local b = raceButton(col, count[r.faction])
			col.files = col.files or {}
			col.files[count[r.faction]] = r.file
			b.index = r.index
			applyFileIcon(b, raceIcon("bouton", r.file), r.faction == "Horde" and RACE_FILE[r.file] ~= nil)
			b.allowed = r.allowed
			b:State(r.index == raceChoice, r.allowed)
			b:Show()
		end
		if r.index == raceChoice then
			selectedRace = r
		end
	end
	local two = math.max(count.Alliance, count.Horde) > 6
	for faction, col in pairs(COLUMNS) do
		for i = count[faction] + 1, #col.buttons do
			col.buttons[i]:Hide()
		end
		arrangeRaces(col, count[faction], two)
	end

	-- Body types
	for _, b in ipairs(bodyButtons) do
		local sexName = (b.sex == SEX_FEMALE) and "female" or "male"
		local selected = (b.sex == sexChoice)
		G.PlaceAtlas(b.icon, "charactercreate-gendericon-" .. sexName .. (selected and "-selected" or ""))
		G.PlaceAtlas(b.veil, "charactercreate-gendericon-" .. sexName)
		b:State(selected, true)
	end

	-- Classes
	hideServerClassMenu()
	local list = readClasses()
	for i, c in ipairs(list) do
		local b = classButton(i)
		b.index = c.index
		classIcon(b, c.file)
		b.allowed = c.allowed
		b:State(c.index == classChoice, c.allowed)
		b.label = splitName(c.name)
		b.name:SetText(b.label)
		b:Show()
	end
	for i = #list + 1, #classButtons do
		classButtons[i]:Hide()
	end
	arrangeClasses(#list)

	-- Detail boxes
	if selectedRace then
		local faction = selectedRace.faction
		-- "bg" is part of the file name (background)
		factionFrameBox.portrait:SetTexture(ART .. "portrait-charactercreate-icon-" .. string.lower(faction or "alliance") .. "bg")
		populate(factionFrameBox, { { "space" }, { "title", TEXT.FACTION[faction] }, { "text", TEXT.LORE[faction] }, { "space" } })

		raceFrameBox.portrait:SetTexture(raceIcon("portrait", selectedRace.file))
		local rows = { { "space" }, { "title", selectedRace.name } }
		-- a race the server adds may have no texts yet: missing lines are left out
		local i = 1
		while _G["ABILITY_INFO_" .. selectedRace.file .. i] do
			if i == 1 then
				table.insert(rows, { "text", TEXT.RACIAL_TRAITS })
			end
			table.insert(rows, { "text", _G["ABILITY_INFO_" .. selectedRace.file .. i] })
			i = i + 1
		end
		local lore = GetFlavorText("RACE_INFO_" .. selectedRace.file, sexChoice)
		if lore and lore ~= "" then
			table.insert(rows, { "text", lore })
		end
		table.insert(rows, { "space" })
		populate(raceFrameBox, rows)
	end
	if classFile then
		local classDisplayName = GetSelectedClass()
		classPortrait(classFrameBox.portrait, string.upper(classFile))
		local rows = { { "space" }, { "title", classDisplayName } }
		-- a class the server adds may have no description yet
		local text = GetFlavorText("CLASS_" .. string.upper(classFile), sexChoice)
		if text and text ~= "" then
			table.insert(rows, { "text", text })
		end
		table.insert(rows, { "space" })
		populate(classFrameBox, rows)
	end

	-- UpdateBackgroundOverlays
	local a = BACKGROUND_ALPHA.className[string.upper(classFile or "")]
		or (selectedRace and BACKGROUND_ALPHA.faction[selectedRace.faction]) or 1
	state.backgroundAlpha = a
	for _, t in ipairs(backgrounds) do
		t:SetAlpha(a)
	end
	if state.mode == 2 then
		backgroundBottom:SetAlpha(0)
	end
end

-- ------------------------------------------------------------ Customization

local character = CreateFrame("Frame", nil, root)
character:SetAllPoints(root)

-- CustomizeOptionsContainerFrame
local container = CreateFrame("Frame", nil, character)
container:SetFrameLevel(character:GetFrameLevel() + 4)
container:EnableMouse(true)
container:SetPoint("TOPRIGHT", character, "TOPRIGHT", 0, -137)
local sizeContainer = bronzeFrame(container, { { "heavybronze-vert-cornerbracket-tr", "TOPRIGHT" }, { "heavybronze-vert-cornerbracket-br", "BOTTOMRIGHT" } })

-- ANCHOR_LEFT (9, -9) tooltip, as on the small buttons
local function leftTooltip(b, text)
	b:SetScript("OnEnter", function(self)
		showTip(self, text, "BOTTOMRIGHT", "TOPLEFT", 9, -9)
	end)
	b:SetScript("OnLeave", function() GlueTooltip:Hide() end)
end

-- ------------------------------------------------------------ Modern models

-- With the client extension wxl-modern-char, a player model of a modern race has its own
-- settings (9 to 29, up to 45), read and changed through ModernLook_* as in BarberShop.lua:
-- ModernLook_Open("creation") when the screen shows ("change" for a paid change of appearance,
-- race or faction), ModernLook_Close() when it hides, so never before CreateCharacter.
-- ModernLook_State() (revision, modern, options, changes) is read every frame: a new revision
-- means everything is read again. While modern is set, the rows show the options that have a
-- choice to make, numbered from 1, in a scrolling list. Without the extension, or when Open or
-- State answers false, the five 3.3.5 settings are shown (named by wxl-forever-ui).
local look = { open = false }   -- open: ModernLook_Open answered true; modern: see below
local modern                    -- { options, offset, rows } while a modern model is shown

local function openLook()
	look.open, look.revision, modern = false, nil, nil
	if not (ModernLook_Open and ModernLook_State and ModernLook_Option and ModernLook_Choice and ModernLook_Turn) then
		return
	end
	if G.Truthy(ModernLook_Open(PAID_SERVICE_TYPE and "change" or "creation")) then
		look.open = true
	else
		ModernLook_Close()
	end
end

local function closeLook()
	if look.open then
		look.open, look.revision, modern = false, nil, nil
		ModernLook_Close()
	end
end

-- Options of the current model that have a choice to make (more than one)
local function modernOptions()
	local list = {}
	local _, _, count = ModernLook_State()
	for option = 1, tonumber(count) or 0 do
		local _, _, choices = ModernLook_Option(option)
		if (tonumber(choices) or 0) > 1 then
			list[#list + 1] = option
		end
	end
	return list
end

-- The extension's option shown by row i
local function optionOf(i)
	return modern and modern.options[modern.offset + i]
end

-- The options open now depend on the other choices (wxl-modern-char Look.cpp, Open): after a
-- change the list is read again and options can come or go, above as below. The list keeps its
-- place on the screen: the option changed from a row (modern.anchor) stays on that row, else the
-- top row's option stays on top; bounded when the list gets shorter. It goes back to the top
-- for another race, sex or class, and on arriving at the page (showMode).
-- one local for these (Lua 5.1: 200 locals in the main function)
local place = {}
function place.who()
	local _, _, class = GetSelectedClass()
	return tostring(GetSelectedRace()) .. ":" .. tostring(GetSelectedSex()) .. ":" .. tostring(class)
end

-- Puts back into new, at its place in old, an option that left the list
function place.putBack(old, new, option)
	local at = 1
	for _, o in ipairs(old) do
		if o == option then
			break
		end
		for j, n in ipairs(new) do
			if n == o then
				at = j + 1
			end
		end
	end
	table.insert(new, at, option)
end

-- Sets modern.offset so the reference option keeps its row in the new list; returns the list.
-- Options that left from above the reference come back (with their single choice) when the list
-- cannot move down to make up for them (already at its top), so the row never moves.
function place.list(old, new)
	local keep = modern.anchor
	if not keep and old and old[modern.offset + 1] then
		keep = { option = old[modern.offset + 1], row = 1 }
	end
	if not (keep and old) then
		return new
	end
	local function find(list, option)
		for j, o in ipairs(list) do
			if o == option then
				return j
			end
		end
	end
	if not find(new, keep.option) then
		place.putBack(old, new, keep.option)
	end
	local j = find(new, keep.option)
	if j < keep.row then
		-- the closest options that left above, nearest first
		local i = find(old, keep.option) or 1
		for k = i - 1, 1, -1 do
			if j >= keep.row then
				break
			end
			if not find(new, old[k]) then
				place.putBack(old, new, old[k])
				j = find(new, keep.option)
			end
		end
	end
	modern.offset = math.max(0, j - keep.row)
	return new
end

-- Reads ModernLook_State; true when the revision changed since the last read
local function readLook()
	if not look.open then
		return false
	end
	local revision, isModern = ModernLook_State()
	if revision == look.revision then
		return false
	end
	look.revision = revision
	if G.Truthy(revision) and G.Truthy(isModern) then
		modern = modern or { offset = 0 }
		local who = place.who()
		if modern.who ~= who then
			modern.who, modern.offset, modern.anchor, modern.options = who, 0, nil, nil
		end
		if not modern.keep then
			modern.options = place.list(modern.options, modernOptions())
		end
	else
		modern = nil
	end
	return true
end

-- RandomizeAppearanceButton
local randomAppearance = CreateFrame("Button", "ForeverUICharacterCreateRandomizeButton", container)
G.SquareIconButton(randomAppearance, "charactercreate-icon-dice", 24, "OVERLAY")
randomAppearance:SetPoint("TOPLEFT", container, "TOPLEFT", 12, -12)
local refreshSettings
randomAppearance:SetScript("OnClick", function()
	if modern and ModernLook_Random then
		modern.anchor = nil
		ModernLook_Random()
	else
		CharacterCreate_Randomize()
	end
	refreshSettings()
end)
leftTooltip(randomAppearance, TEXT.RANDOMIZE_APPEARANCE)

-- Show / hide the equipment (Maitre, 23/12/2026; camelot has no such button): wxl-modern-char's
-- ModernLook_SetDressed(0 or 1), between ModernLook_Open and ModernLook_Close, which both put
-- the clothes back; the model is not rebuilt. Shown dressed at each opening of the screen, kept
-- while it stays open; hidden without that function.
local dressButton = CreateFrame("Button", "ForeverUICharacterCreateDressButton", container)
G.SquareIconButton(dressButton, "charactercreate-icon-customize-torso", 26, "OVERLAY")
dressButton:SetPoint("TOPLEFT", randomAppearance, "TOPRIGHT", -5, 0)
-- The eye (equipment hidden) in front of the torso, centered on it, moving with it when pressed:
-- the torso is OVERLAY over the button's ARTWORK art, so the eye is on a child frame, whose
-- textures draw over all of the button's (Maitre, 23/12/2026 08:38: the eye was behind, low right)
dressButton.markFrame = CreateFrame("Frame", nil, dressButton)
dressButton.markFrame:SetAllPoints(dressButton)
dressButton.markFrame:SetFrameLevel(dressButton:GetFrameLevel() + 1)
dressButton.markFrame:EnableMouse(false)
dressButton.mark = dressButton.markFrame:CreateTexture(nil, "OVERLAY")
G.PlaceAtlas(dressButton.mark, "transmog-icon-hidden", true)
dressButton.mark:SetWidth(22)
dressButton.mark:SetHeight(18)
dressButton.mark:SetPoint("CENTER", dressButton.foreverIcon, "CENTER")
dressButton.mark:Hide()
local function dressed()
	return not dressButton.undressed
end
local function paintDress()
	G.SetShown(dressButton.mark, not dressed())
	dressButton.foreverIcon:SetDesaturated(not dressed())
end
-- shown only while the extension can dress and undress this screen's character
local function updateDressButton()
	local can = ModernLook_SetDressed ~= nil and look.open
	if not can then
		dressButton.undressed = nil
	end
	G.SetShown(dressButton, can)
	paintDress()
end
-- Arriving at the customization page the character is shown without its equipment, the button
-- lit; back on the races and classes page it is dressed again (Maitre, 24/12/2026 15:36). The
-- extension keeps the choice through race, sex and class changes (OnDressNew).
function dressButton.forPage(page)
	if ModernLook_SetDressed and look.open then
		dressButton.undressed = not G.Truthy(ModernLook_SetDressed(page == 1 and 1 or 0))
	else
		dressButton.undressed = nil
	end
	updateDressButton()
end
dressButton:SetScript("OnClick", function(self)
	PlaySound("igMainMenuOptionCheckBoxOn")
	local result = ModernLook_SetDressed(dressed() and 0 or 1)
	self.undressed = not G.Truthy(result)
	paintDress()
	if GlueTooltip:IsShown() then
		self:GetScript("OnEnter")(self)
	end
end)
dressButton:SetScript("OnEnter", function(self)
	showTip(self, dressed() and TEXT.HIDE_EQUIPMENT or TEXT.SHOW_EQUIPMENT, "BOTTOMRIGHT", "TOPLEFT", 9, -9)
end)
dressButton:SetScript("OnLeave", function() GlueTooltip:Hide() end)

-- The races of two forms (Maitre, 24/12/2026 15:36): CharCustomizeFrame.AlteredForms, two round
-- buttons at the top right of the customization (79 x 79, TOPRIGHT -41,-37, 18 apart), the native
-- form then the other, the one shown checked, tooltip CHARACTER_FORM with the form's race name.
-- wxl-modern-char's ModernLook_Form() (forms, current, race of the model shown) and
-- ModernLook_SetForm(1 or 2) show the other form; the race kept is the character's (a preview
-- only). Hidden without these functions, for a race of one form, on a paid change and on the races
-- page (SetMode: SetViewingAlteredForm(false)); wxl-forever-ui's ForeverUI_SetCreationForm gives the
-- framing the race shown (its size and the zoom on the head).
local forms = { buttons = {} }
forms.row = CreateFrame("Frame", nil, character)
forms.row:SetFrameLevel(character:GetFrameLevel() + 4)
forms.row:SetWidth(79 * 2 + 18)
forms.row:SetHeight(79)
forms.row:SetPoint("TOPRIGHT", character, "TOPRIGHT", -41, -37)
forms.row:Hide()
-- forms, current, race shown: 1, 1, nil without the functions or the session
function forms.read()
	if not (ModernLook_Form and ModernLook_SetForm and look.open) or PAID_SERVICE_TYPE then
		return 1, 1, nil
	end
	local n, current, race = ModernLook_Form()
	return tonumber(n) or 1, tonumber(current) or 1, tonumber(race)
end
-- the framing follows the race shown (0: the character's own)
function forms.frame(current, race)
	if ForeverUI_SetCreationForm then
		ForeverUI_SetCreationForm(current == 2 and race or 0)
		-- the size is set with the facing: placed again at the same angle
		SetCharacterCreateFacing(GetCharacterCreateFacing())
	end
end
-- name and icon of form i of the race picked
function forms.look(i)
	local index = GetSelectedRace()
	local t = { GetAvailableRaces() }
	local file = string.upper(t[(index - 1) * 3 + 2] or "")
	if i == 1 then
		return t[(index - 1) * 3 + 1] or "", raceIcon("bouton", file)
	end
	if file == "WORGEN" then
		for j = 2, #t, 3 do
			if string.upper(t[j] or "") == "HUMAN" then
				return t[j - 1] or "", ART .. "bouton-raceicon128-human-" .. sex()
			end
		end
		return "", ART .. "bouton-raceicon128-human-" .. sex()
	end
	return TEXT.FORM_VISAGE or "", ART .. "bouton-raceicon128-dracthyrvisage-" .. sex()
end
function forms.update()
	local n, current, race = forms.read()
	local shown = n == 2 and state.mode == 2
	G.SetShown(forms.row, shown)
	if forms.current ~= (shown and current or 1) or forms.race ~= race then
		forms.current, forms.race = shown and current or 1, race
		if ForeverUI_SetCreationForm then ForeverUI_SetCreationForm(forms.current == 2 and race or 0) end
	end
	if not shown then
		return
	end
	for i, b in ipairs(forms.buttons) do
		local name, icon = forms.look(i)
		b.name = name
		applyFileIcon(b, icon, true)   -- flipTextures, as CharCustomizeAlteredFormButtonTemplate
		b:State(i == current, true)
	end
end
-- a click: that form, the list of its options from the top
function forms.choose(i)
	if not (ModernLook_SetForm and G.Truthy(ModernLook_SetForm(i))) then
		forms.update()
		return
	end
	local _, current, race = forms.read()
	forms.current, forms.race = current, race
	forms.frame(current, race)
	if modern then
		modern.offset, modern.anchor, modern.options = 0, nil, nil
	end
	refreshSettings()
	forms.update()
end
-- back to the native form (the races page, the screen hidden): the extension redraws it only so
function forms.reset()
	if ModernLook_SetForm and look.open and forms.current == 2 then
		ModernLook_SetForm(1)
	end
	forms.current, forms.race = 1, nil
	if ForeverUI_SetCreationForm then
		ForeverUI_SetCreationForm(0)
	end
	forms.row:Hide()
end
for i = 1, 2 do
	local b = roundButton(forms.row, 79, 86, 116, 0.5)
	b:SetPoint("TOPRIGHT", forms.row, "TOPRIGHT", (i - 2) * (79 + 18), 0)
	b:SetScript("OnClick", function(self)
		PlaySound("gsCharacterCreationClass")
		if not self.selected then
			forms.choose(i)
		end
	end)
	b:SetScript("OnEnter", function(self)
		showTip(self, string.format(TEXT.CHARACTER_FORM or "%s", self.name or ""), "TOPRIGHT", "BOTTOMLEFT", 0, -5)
	end)
	b:SetScript("OnLeave", function() GlueTooltip:Hide() end)
	forms.buttons[i] = b
end

-- CharacterCustomizeOptions. Rows are 46 apart instead of camelot's 48 while the panel
-- keeps camelot's height, leaving more room at the bottom
local ROW_W, ROW_H, ROW_GAP, CAMELOT_GAP = 265, 38, 46, 48
local settings = CreateFrame("Frame", nil, container)
settings:SetWidth(300)
settings:SetHeight(5 * ROW_H + 4 * ROW_GAP)
settings:SetPoint("TOPRIGHT", container, "TOPRIGHT", -10, -80)
sizeContainer(360, 80 + 5 * ROW_H + 4 * CAMELOT_GAP + 20)

-- WowStyle2IconButton: background per state, icon offset when pressed.
-- direction: "back" or "next"; action: OnClick handler
local function settingArrow(parent, direction, action)
	local b = CreateFrame("Button", nil, parent)
	b:SetScale(1.7)
	b:SetWidth(26)
	b:SetHeight(25)
	b.background = b:CreateTexture(nil, "BACKGROUND")
	b.background:SetPoint("CENTER", b, "CENTER")
	b.icon = b:CreateTexture(nil, "OVERLAY")
	local function paint()
		local background = "common-dropdown-c-button"
		if b.down and b.hovered then
			background = "common-dropdown-c-button-pressedhover-2"
		elseif b.hovered then
			background = "common-dropdown-c-button-hover-2"
		elseif b.down then
			background = "common-dropdown-c-button-pressed-2"
		end
		G.PlaceAtlas(b.background, background, true)
		G.PlaceAtlas(b.icon, "common-dropdown-icon-" .. direction, true)
		b.icon:ClearAllPoints()
		b.icon:SetPoint("CENTER", b, "CENTER", b.down and 2 or 0, b.down and -1 or 0)
	end
	b:SetScript("OnEnter", function() b.hovered = true; paint() end)
	b:SetScript("OnLeave", function() b.hovered = false; paint() end)
	b:SetScript("OnMouseDown", function() b.down = true; paint() end)
	b:SetScript("OnMouseUp", function() b.down = false; paint() end)
	b:SetScript("OnClick", action)
	paint()
	return b
end

-- One row: [<] [box] [>] (DropdownWithSteppersLargeTemplate)
local rows = {}
local wireRow   -- the box's scripts (list, hover, wheel), given to every row, the late ones too
local autoZoom  -- zooms on the head or the body for the setting of row i (set with the zoom below)

-- One step on row i: the extension's option, or the 3.3.5 setting
local function stepSetting(i, backward)
	if autoZoom then
		autoZoom(i)
	end
	if modern then
		local option = optionOf(i)
		if option then
			modern.anchor = { option = option, row = i }
			ModernLook_Turn(option, backward and -1 or 1)
		end
	elseif backward then
		CharacterCustomization_Left(i)
	else
		CharacterCustomization_Right(i)
	end
end

local function makeRow(i)
	local row = CreateFrame("Frame", nil, settings)
	row.i = i
	row:SetWidth(ROW_W)
	row:SetHeight(ROW_H)
	row:SetPoint("TOPLEFT", settings, "TOPLEFT", 0, -(i - 1) * (ROW_H + ROW_GAP))
	local cell = CreateFrame("Frame", nil, row)
	cell:SetScale(1.55)
	cell:SetWidth(122)
	cell:SetHeight(25)
	cell:SetPoint("CENTER", row, "CENTER")
	local background = G.StretchedAtlas(cell, "common-dropdown-c-button", "BACKGROUND")
	background.rect:SetPoint("TOPLEFT", cell, "TOPLEFT", -7, 7)
	background.rect:SetPoint("BOTTOMRIGHT", cell, "BOTTOMRIGHT", 7, -7)
	row.cell, row.background = cell, background
	row.text = cell:CreateFontString(nil, "OVERLAY")
	row.text:SetFontObject(G.Font("GameFontNormal"))
	row.text:SetTextColor(1, 0.82, 0)
	row.text:SetJustifyH("CENTER")
	row.text:SetHeight(20)
	row.text:SetPoint("LEFT", cell, "LEFT", 13, 0)
	row.text:SetPoint("RIGHT", cell, "RIGHT", -13, 0)
	local minus = settingArrow(row, "back", function()
		stepSetting(i, true)
		refreshSettings(i)
	end)
	minus:SetPoint("RIGHT", cell, "LEFT", -5, 0)
	local plus = settingArrow(row, "next", function()
		stepSetting(i, false)
		refreshSettings(i)
	end)
	plus:SetPoint("LEFT", cell, "RIGHT", 4, 0)
	-- Mode 2: setting name above the row (Label of DropdownWithSteppersAndLabelLargeTemplate),
	-- choice number in the box (SelectionNumber, 25 x 20, centered in SelectionDetails),
	-- hover arrow (12 x 5 at BOTTOM, -5) and a box button that opens the list
	row.title = row:CreateFontString(nil, "ARTWORK")
	row.title:SetFontObject(G.Font("SystemFont_Shadow_Large"))
	row.title:SetPoint("BOTTOMLEFT", minus, "TOPLEFT", 2, 4)
	row.number = cell:CreateFontString(nil, "OVERLAY")
	row.number:SetFontObject(G.Font("GameFontNormal"))
	row.number:SetTextColor(1, 0.82, 0)
	row.number:SetJustifyH("LEFT")
	row.number:SetWidth(25)
	row.number:SetHeight(20)
	row.number:SetPoint("CENTER", cell, "CENTER")
	-- ColorSwatch1 and its glow (ColorSwatch1Glow, ADD): the swatch replaces the number in the
	-- box (hideNumber), centered
	row.swatch = cell:CreateTexture(nil, "ARTWORK")
	G.PlaceAtlas(row.swatch, "charactercreate-customize-palette", true)
	row.swatch:SetPoint("CENTER", cell, "CENTER")
	row.swatch:Hide()
	row.glow = cell:CreateTexture(nil, "ARTWORK")
	G.PlaceAtlas(row.glow, "charactercreate-customize-palette-glow", true)
	row.glow:SetBlendMode("ADD")
	row.glow:SetPoint("CENTER", row.swatch, "CENTER")
	row.glow:Hide()
	row.arrow = cell:CreateTexture(nil, "OVERLAY")
	G.PlaceAtlas(row.arrow, "common-dropdown-c-button-hover-arrow")
	row.arrow:SetWidth(12)
	row.arrow:SetHeight(5)
	row.arrow:SetPoint("BOTTOM", cell, "BOTTOM", 0, -5)
	row.arrow:Hide()
	row.button = CreateFrame("Button", nil, cell)
	row.button:SetAllPoints(cell)
	row.button:EnableMouseWheel(true)
	row.button:Hide()
	rows[i] = row
	if wireRow then
		wireRow(row)
	end
	return row
end
for i = 1, 5 do
	makeRow(i)
end

-- The name in the box whole (Maitre, 23/12/2026 08:38: « Pendentif en j… »): the font smaller just
-- enough, down to boxMin; then on two lines (cut at the space that gives the shortest lines), from
-- boxTwoLines down to boxMin; past that the client cuts it with dots and the box's tooltip gives it whole
-- (fields of settings: this file is at Lua 5.1's 200 locals)
settings.boxMin, settings.boxTwoLines = 9, 11
settings.boxMeasure = settings:CreateFontString(nil, "OVERLAY")
settings.boxMeasure:SetAlpha(0)
function settings.fitBox(row, text)
	local m = settings.boxMeasure
	local file, base, flags = G.Font("GameFontNormal"):GetFont()
	local room = (row.cell:GetWidth() or 122) - 26
	local function fits(t, size)
		m:SetFont(file, size, flags)
		m:SetText(t)
		return (m:GetStringWidth() or 0) <= room
	end
	local function place(t, size, lines)
		row.text:SetFont(file, size, flags)
		row.text:SetHeight(lines == 2 and 25 or 20)
		row.text:SetText(t)
	end
	row.fullName = nil
	local size = base
	while size >= settings.boxMin do
		if fits(text, size) then
			return place(text, size, 1)
		end
		size = size - 0.5
	end
	-- two lines: the cut whose longer line is the shortest
	local best, bestWide
	for at in string.gmatch(text, "() ") do
		local t = string.sub(text, 1, at - 1) .. "\n" .. string.sub(text, at + 1)
		m:SetFont(file, settings.boxMin, flags)
		m:SetText(t)
		local w = m:GetStringWidth() or 0
		if not bestWide or w < bestWide then
			best, bestWide = t, w
		end
	end
	if best then
		size = math.min(base, settings.boxTwoLines)
		while size >= settings.boxMin do
			if fits(best, size) then
				return place(best, size, 2)
			end
			size = size - 0.5
		end
	end
	row.fullName = text
	place(text, settings.boxMin, 1)
end

-- ------------------------------------------------------------ Mode 2: choices

-- The wxl-forever-ui extension (WarcraftXL) makes CycleCharCustomization(setting,
-- offset) return the setting's index; an offset of 0 changes nothing. The number shown is
-- the choice's rank among valid choices, from 1. Without the extension (or no appearance object
-- yet): no number, mode 1. Valid choices are computed (compute) from client data
-- (ForeverUIGlueChoices.lua) with the engine rules mirrored in tools/customization_choices.py.
-- Stepping the engine through them redraws the character at each step (skins flicker, FPS
-- drops), so the engine is only enumerated as a fallback, when its value is missing.
local lists = {}

-- Current engine index of setting i (with the extension only), or nil
local function index(i)
	if modern then
		local option = optionOf(i)
		if not option then
			return nil
		end
		local _, at = ModernLook_Option(option)
		return tonumber(at)
	end
	local v = CycleCharCustomization(i, 0)
	if type(v) == "number" then
		return v
	end
end

local function rank(list, v)
	for k, x in ipairs(list) do
		if x == v then
			return k
		end
	end
end

-- Full cycle of a setting: it stops back on the starting choice, so the setting ends
-- where it was
local function enumerate(i)
	local origin = index(i)
	if not origin then
		return nil
	end
	local loop, position = { origin }, { [origin] = 1 }
	for _ = 1, 255 do
		local v = CycleCharCustomization(i, 1)
		if type(v) ~= "number" or v == origin then
			break
		end
		if position[v] then
			-- Start outside the cycle (should not happen): keep the cycle only
			local cycle = {}
			for k = position[v], #loop do
				cycle[#cycle + 1] = loop[k]
			end
			loop = cycle
			break
		end
		loop[#loop + 1] = v
		position[v] = #loop
	end
	-- In engine order, from the lowest index
	local first = 1
	for k = 2, #loop do
		if loop[k] < loop[first] then
			first = k
		end
	end
	local list = {}
	for k = 0, #loop - 1 do
		list[#list + 1] = loop[(first - 1 + k) % #loop + 1]
	end
	return list
end

-- Valid choices of setting i (1 skin, 2 face, 3 hair style, 4 hair color, 5 facial hair),
-- computed from the CharSections cells [section][variation][color] (section 0 skin, 1 face,
-- 2 facial hair, 3 hair, 4 underwear) and the engine rules (Wow.exe 0x4EB150, 0x4EB710,
-- 0x4F0490, 0x4EB500, 0x4EBCA0), in ascending order as the engine walks them
local function compute(i)
	local race = G.choice and readRaces()[GetSelectedRace()]
	local d = race and G.choice[race.file]
	d = d and d[(GetSelectedSex() == SEX_FEMALE) and 1 or 0]
	if not d then
		return nil
	end
	-- Flags: one bit for regular classes, another for the death knight
	local _, className = GetSelectedClass()
	local weight = (className == "DEATHKNIGHT") and 2 or 1
	local function count(section, var)
		local s = var and d[section][var]
		return s and string.len(s) or 0
	end
	local function isAvailable(section, var, col)
		local s = var and d[section][var]
		local c = s and string.byte(s, col + 1)
		c = c and c - 48                -- "0".."3"; "." (no row) gives < 0
		return c ~= nil and c >= 0 and math.floor(c / weight) % 2 == 1
	end
	local function hasColor(section, var, test)
		for c = 0, count(section, var) - 1 do
			if test(c) then
				return true
			end
		end
		return false
	end
	local list = {}
	if i == 1 then
		-- Skin: must fit the current face and the underwear
		local face = index(2)
		for c = 0, count(0, 0) - 1 do
			if isAvailable(0, 0, c) and isAvailable(1, face, c) and isAvailable(4, 0, c) then
				list[#list + 1] = c
			end
		end
	elseif i == 2 then
		-- Face: at least one skin color fits it
		for v = 0, d[1].n - 1 do
			if hasColor(1, v, function(c) return isAvailable(1, v, c) and isAvailable(0, 0, c) and isAvailable(4, 0, c) end) then
				list[#list + 1] = v
			end
		end
	elseif i == 3 then
		-- Hair style: at least one color
		for s = 0, d[3].n - 1 do
			if hasColor(3, s, function(c) return isAvailable(3, s, c) end) then
				list[#list + 1] = s
			end
		end
	elseif i == 4 then
		-- Hair color: those of the current hair style
		local hairStyle = index(3)
		for c = 0, count(3, hairStyle) - 1 do
			if isAvailable(3, hairStyle, c) then
				list[#list + 1] = c
			end
		end
	else
		-- Facial hair: if the (facial hair, hair color) cell exists, the styles with at least one
		-- color; otherwise all styles
		local facialHair, color = index(5), index(4)
		if facialHair and color and facialHair < d[2].n and color < count(2, facialHair) then
			for v = 0, d[2].n - 1 do
				if hasColor(2, v, function(c) return isAvailable(2, v, c) end) then
					list[#list + 1] = v
				end
			end
		else
			for v = 0, (d.facialHairs or 0) - 1 do
				list[#list + 1] = v
			end
		end
	end
	return list
end

-- Moves setting i to choice target (an engine index) by the shortest path
local function goTo(i, target)
	if modern then
		-- from the look held when the list opened: a choice can move other options with it
		local option, at = optionOf(i), index(i)
		if option and at and target then
			modern.anchor = { option = option, row = i }
			if ModernLook_Restore then
				ModernLook_Restore()
				at = index(i) or at
			end
			ModernLook_Turn(option, target - at)
		end
		return
	end
	local list = lists[i]
	if not list then
		return
	end
	local n, p, q = #list, rank(list, index(i)), rank(list, target)
	if not p or not q then
		return
	end
	local forward, backward = (q - p) % n, (p - q) % n
	if forward <= backward then
		for _ = 1, forward do
			CycleCharCustomization(i, 1)
		end
	else
		for _ = 1, backward do
			CycleCharCustomization(i, -1)
		end
	end
end

-- Swatch color of a choice (camelot: the choice's swatchColor1), read from the choice's
-- texture by tools/customization_colors.py (ForeverUIGlueColors.lua). Only skin (1) and
-- hair color (4) have one, as in camelot.
local SWATCHES = { [1] = "skinColor", [4] = "hair" }

-- Scenery lighting: each scenery lights the character with its RaceLights (set by
-- SetLighting). The death knight's has only a blue-cyan ambient that makes pale skin bluish;
-- the orc's has an orange directional that turns cyan green. The skin swatch is tinted to
-- match: full ambient, half directional (a body gets only part of it), normalized to 1 on
-- the strongest component.
local DIRECTIONAL_SHARE = 0.5
local function sceneryTint()
	local name = GetCreateBackgroundModel and GetCreateBackgroundModel()
	local lights = name and RaceLights and RaceLights[string.upper(name)]
	if not lights then
		return nil
	end
	local r, g, b = 0, 0, 0
	for _, l in ipairs(lights) do
		-- { enabled, omni, direction x3, ambient (intensity, r, g, b),
		-- directional (intensity, r, g, b) }
		if l[1] == 1 then
			r = r + l[6] * l[7] + l[10] * l[11] * DIRECTIONAL_SHARE
			g = g + l[6] * l[8] + l[10] * l[12] * DIRECTIONAL_SHARE
			b = b + l[6] * l[9] + l[10] * l[13] * DIRECTIONAL_SHARE
		end
	end
	local m = math.max(r, g, b)
	if m <= 0 then
		return nil
	end
	return r / m, g / m, b / m
end

-- Swatch color { r, g, b } of choice v of setting i, or nil
local function colorOf(i, v)
	if modern then
		local option = optionOf(i)
		if not (option and v) then
			return nil
		end
		local _, color = ModernLook_Choice(option, v)
		color = tonumber(color)
		if not color or color == 0 then
			return nil
		end
		return { math.floor(color / 65536) / 255, math.floor(color / 256) % 256 / 255, color % 256 / 255 }
	end
	local kind = SWATCHES[i]
	local race = kind and v and G.colors and readRaces()[GetSelectedRace()]
	local t = race and G.colors[race.file]
	t = t and t[(GetSelectedSex() == SEX_FEMALE) and 1 or 0]
	t = t and t[kind]
	local c = t and t[v]
	if c and kind == "skinColor" then
		local r, g, b = sceneryTint()
		if r then
			return { c[1] * r, c[2] * g, c[3] * b }
		end
	end
	return c
end

-- Name of a choice (in the box and the list): the patched client returns, from
-- CycleCharCustomization(setting, 0, n), the index then the name of choice n
-- (BarberShopStyle.dbc, client language) or nil. Older patches return only the index, so
-- only a two-value answer counts. Only skin, hair style and facial hair have names
-- (tauren skins are empty).
local NAMED = { [1] = true, [3] = true, [5] = true }
local function second(...)
	if select("#", ...) == 2 then
		return (select(2, ...))
	end
end
local function nameOf(i, v)
	if modern then
		local option = optionOf(i)
		local name = option and v and ModernLook_Choice(option, v)
		return (type(name) == "string" and name ~= "") and name or nil
	end
	if not (NAMED[i] and v) then
		return nil
	end
	local name = second(CycleCharCustomization(i, 0, v))
	if type(name) == "string" and name ~= "" then
		return name
	end
end

-- ------------------------------------------------------------ Mode 2: open list

-- MenuStyle2: common-dropdown-c-bg from (-17, 12) to (17, -22), margins 3 / 6 / 3 / 7, at
-- the box's scale, TOPRIGHT on its BOTTOMRIGHT. Vertical grid: 1 column up to 10 choices,
-- 2 up to 24, 3 up to 36, 4 beyond, more if the list would come within 100 of the bottom.
-- Entries are 20 high (DarkMenuElement: details 14 from the edge, 116 wide on one column,
-- 42 on several, 108 with names, plus 14; wider for the longest name); SelectionName right of the number, whole (not
-- capped as in camelot). Hover: common-dropdown-customize-mouseover at 0.15 and
-- a preview on the character; current choice gold, others gray; a click selects and closes.
local menu = CreateFrame("Frame", "ForeverUICharacterCreateChoiceMenu", character)
menu:SetFrameStrata("FULLSCREEN_DIALOG")
menu:SetFrameLevel(20)
menu.normalScale = 1.55   -- (a field: this file is at Lua 5.1's 200 locals)
menu:SetScale(menu.normalScale)
menu:EnableMouse(true)
menu:Hide()
local menuBackground = G.StretchedAtlas(menu, "common-dropdown-c-bg", "BACKGROUND")
menuBackground.rect:SetPoint("TOPLEFT", menu, "TOPLEFT", -17, 12)
menuBackground.rect:SetPoint("BOTTOMRIGHT", menu, "BOTTOMRIGHT", 17, -22)
-- A click outside the list closes it without choosing
local catcher = CreateFrame("Button", nil, character)
catcher:SetFrameStrata("FULLSCREEN_DIALOG")
catcher:SetFrameLevel(10)
catcher:SetAllPoints(GlueParent)
catcher:Hide()
-- Measures name widths on a never-constrained string (a reused entry would measure within
-- the width set for the previous one)
local measure = menu:CreateFontString(nil, "OVERLAY")
measure:SetFontObject(G.Font("GameFontNormal"))
measure:SetAlpha(0)

local isOpen        -- { row, selected } while a list is open
local entries = {}
local paintDropdown

-- Deliberate deviation: camelot previews on hover; here, for the 3.3.5 settings, only after
-- resting PREVIEW_DELAY on a row (modern options are shown at once, see entry()). Each preview makes the engine rebuild the character textures, which stalls at high
-- resolution, so sweeping the list triggers only one. The frame after a stall gets the whole
-- stall as elapsed time and would empty the next row's delay at once, so the hover frame
-- does not count and a frame never counts more than PREVIEW_MAX_STEP.
local PREVIEW_DELAY = 0.1
local PREVIEW_MAX_STEP = 0.05
local preview        -- { k, pending, fresh }: hovered entry, not shown yet
menu:SetScript("OnUpdate", function(_, elapsed)
	if not preview then
		return
	end
	if preview.fresh then
		preview.fresh = false
		return
	end
	preview.pending = preview.pending - math.min(elapsed, PREVIEW_MAX_STEP)
	if preview.pending <= 0 then
		local k = preview.k
		preview = nil
		if isOpen then
			goTo(isOpen.row.i, lists[isOpen.row.i][k])
		end
	end
end)

local function forgetMenu()
	if modern then
		modern.keep = nil
	end
	isOpen = nil
	preview = nil
	menu:Hide()
	catcher:Hide()
end

-- keep: retain the hovered choice; otherwise go back to the current choice
local function closeMenu(keep)
	local o = isOpen
	if not o then
		return
	end
	forgetMenu()
	if keep then
		refreshSettings(o.row.i)
	else
		goTo(o.row.i, o.selected)
		paintDropdown(o.row)
	end
end
catcher:SetScript("OnClick", function() closeMenu(false) end)

-- List entry k, created on first use
local function entry(k)
	if entries[k] then
		return entries[k]
	end
	local e = CreateFrame("Button", nil, menu)
	e:SetHeight(20)
	e.hover = G.StretchedAtlas(e, "common-dropdown-customize-mouseover", "BACKGROUND")
	e.hover.rect:SetAllPoints(e)
	e.hover.rect:SetAlpha(0.15)
	for _, t in ipairs(e.hover.pieces) do
		t:SetAlpha(0.15)
	end
	e.hover:SetShown(false)
	e.number = e:CreateFontString(nil, "OVERLAY")
	e.number:SetFontObject(G.Font("GameFontNormal"))
	e.number:SetJustifyH("LEFT")
	e.number:SetWidth(25)
	e.number:SetHeight(20)
	e.number:SetPoint("TOPLEFT", e, "TOPLEFT", 14, 0)
	e.name = e:CreateFontString(nil, "OVERLAY")
	e.name:SetFontObject(G.Font("GameFontNormal"))
	e.name:SetJustifyH("LEFT")
	e.name:SetHeight(20)
	e.name:SetPoint("LEFT", e.number, "RIGHT", 0, 0)
	-- ColorSwatch1 right of the number, its glow, and ColorSelected (the current choice)
	-- 4 left of the swatch
	e.swatch = e:CreateTexture(nil, "ARTWORK")
	G.PlaceAtlas(e.swatch, "charactercreate-customize-palette", true)
	e.swatch:SetPoint("LEFT", e.number, "RIGHT", 0, 0)
	e.glow = e:CreateTexture(nil, "ARTWORK")
	G.PlaceAtlas(e.glow, "charactercreate-customize-palette-glow", true)
	e.glow:SetBlendMode("ADD")
	e.glow:SetPoint("CENTER", e.swatch, "CENTER")
	e.selected = e:CreateTexture(nil, "ARTWORK")
	G.PlaceAtlas(e.selected, "charactercreate-customize-palette-selected", true)
	e.selected:SetPoint("LEFT", e.swatch, "LEFT", -4, 0)
	e:SetScript("OnEnter", function(self)
		self.hover:SetShown(true)
		if isOpen and modern then
			-- modern options: shown at once. wxl-modern-char composes on its own thread, one job per
			-- character at a time, and takes the last look wanted when it is free: a sweep piles
			-- nothing up (Maitre, 23/12/2026 03:16, « rebond » au survol)
			preview = nil
			goTo(isOpen.row.i, lists[isOpen.row.i][self.k])
		elseif isOpen then
			preview = { k = self.k, pending = PREVIEW_DELAY, fresh = true }
		end
	end)
	e:SetScript("OnLeave", function(self)
		self.hover:SetShown(false)
		if preview and preview.k == self.k then
			preview = nil
		end
	end)
	e:SetScript("OnClick", function(self)
		if isOpen then
			preview = nil
			PlaySound("gsCharacterCreationLook")
			goTo(isOpen.row.i, lists[isOpen.row.i][self.k])
			closeMenu(true)
		end
	end)
	entries[k] = e
	return e
end

local function openMenu(row)
	local list = lists[row.i]
	if not list then
		return
	end
	if autoZoom then
		autoZoom(row.i)
	end
	local n = #list
	local selected = rank(list, index(row.i)) or 1
	local columns = (n > 36 and 4) or (n > 24 and 3) or (n > 10 and 2) or 1
	local rowLines = math.ceil(n / columns)
	-- compactionMargin: the list's top is the box's bottom; a box low on the screen opens its
	-- list upward when there is more room above, so the list stays on the screen
	local up = false
	local maxRows = math.huge
	local top, high = row.cell:GetBottom(), row.cell:GetTop()
	if top then
		local maxValue = math.max(1, math.floor((top - 100) / 20))
		local screen = GlueParent:GetHeight() * GlueParent:GetEffectiveScale() / row.cell:GetEffectiveScale()
		local above = high and math.floor((screen - high - 20) / 20) or 0
		if rowLines > maxValue and above > maxValue then
			up, maxValue = true, above
		end
		if rowLines > maxValue then
			columns = math.ceil(n / maxValue)
			rowLines = math.ceil(n / columns)
		end
		maxRows = maxValue
	end
	-- AdjustWidth: on several columns, number (25) + ColorSwatch2 (36) + 18 when choices have
	-- a color, 42 otherwise
	local colors = colorOf(row.i, list[1]) and true
	local names = {}
	local anyNamed = false
	if not colors then
		for k = 1, n do
			names[k] = nameOf(row.i, list[k])
			anyNamed = anyNamed or names[k] ~= nil
		end
	end
	local details = 116
	if columns > 1 then
		details = (colors and (25 + 36 + 18)) or (anyNamed and 108) or 42
	end
	-- Deviation (Maitre, 23/12/2026 08:38: names cut and past the frame): the entries are as wide as
	-- the longest name, number and margins included, on every column
	local longest = 0
	for k = 1, n do
		if names[k] then
			measure:SetText(names[k])
			longest = math.max(longest, measure:GetStringWidth() or 0)
		end
	end
	if anyNamed then
		details = math.max(details, 25 + math.ceil(longest) + 2)
	end
	local width = 14 + details + 14
	-- The list grows to the left from the box's right edge and stays on the screen (its background
	-- reaches 17 beyond it): fewer columns while the rows still fit, else the whole list smaller
	menu:SetScale(menu.normalScale)
	local right = row.cell:GetRight()
	if right then
		local room = right * row.cell:GetEffectiveScale() / menu:GetEffectiveScale() - 17 - 4
		local function wide(c) return 3 + c * width + 3 end
		while columns > 1 and wide(columns) > room and math.ceil(n / (columns - 1)) <= maxRows do
			columns = columns - 1
		end
		rowLines = math.ceil(n / columns)
		if wide(columns) > room and room > 0 then
			menu:SetScale(menu.normalScale * room / wide(columns))
		end
	end
	menu:ClearAllPoints()
	if up then
		menu:SetPoint("BOTTOMRIGHT", row.cell, "TOPRIGHT")
	else
		menu:SetPoint("TOPRIGHT", row.cell, "BOTTOMRIGHT")
	end
	menu:SetWidth(3 + columns * width + 3)
	menu:SetHeight(6 + rowLines * 20 + 7)
	for k = 1, n do
		local e = entry(k)
		e.k = k
		e:SetWidth(width)
		e:ClearAllPoints()
		e:SetPoint("TOPLEFT", menu, "TOPLEFT", 3 + math.floor((k - 1) / rowLines) * width, -(6 + ((k - 1) % rowLines) * 20))
		e.number:SetText(k)
		local name = names[k]
		if name then
			measure:SetText(name)
			e.name:SetWidth(math.ceil(measure:GetStringWidth() or 0) + 1)
			e.name:SetText(name)
		end
		G.SetShown(e.name, name)
		if k == selected then
			e.number:SetTextColor(1, 0.82, 0)
			e.name:SetTextColor(1, 0.82, 0)
		else
			e.number:SetTextColor(0.5, 0.5, 0.5)
			e.name:SetTextColor(0.5, 0.5, 0.5)
		end
		e.hover:SetShown(false)
		local color = colorOf(row.i, list[k])
		if color then
			e.swatch:SetVertexColor(color[1], color[2], color[3])
		end
		G.SetShown(e.swatch, color)
		G.SetShown(e.glow, color)
		G.SetShown(e.selected, color and k == selected)
		e:Show()
	end
	for k = n + 1, #entries do
		entries[k]:Hide()
	end
	isOpen = { row = row, selected = list[selected] }
	if modern then
		-- choices tried from the list start from this look (goTo); the rows stay as they are
		modern.keep = true
		if ModernLook_Hold then
			ModernLook_Hold()
		end
	end
	menu:Show()
	catcher:Show()
	paintDropdown(row)
end

-- WowStyle2Dropdown: background per state (pressed, hovered, open), arrow on hover,
-- details offset by (1, -1) when pressed
paintDropdown = function(row)
	local b = row.button
	local name = "common-dropdown-c-button"
	if b.down and b.hovered then
		name = "common-dropdown-c-button-pressedhover-1"
	elseif b.down then
		name = "common-dropdown-c-button-pressed-1"
	elseif b.hovered then
		name = "common-dropdown-c-button-hover-1"
	elseif isOpen and isOpen.row == row then
		name = "common-dropdown-c-button-open"
	end
	row.background:Place(name)
	G.SetShown(row.arrow, b.hovered)
	local dx, dy = b.down and 1 or 0, b.down and -1 or 0
	row.number:ClearAllPoints()
	row.number:SetPoint("CENTER", row.cell, "CENTER", dx, dy)
	row.swatch:ClearAllPoints()
	row.swatch:SetPoint("CENTER", row.cell, "CENTER", dx, dy)
	row.text:ClearAllPoints()
	row.text:SetPoint("LEFT", row.cell, "LEFT", 13 + dx, dy)
	row.text:SetPoint("RIGHT", row.cell, "RIGHT", -13 + dx, dy)
end

-- Rows made after the first five (refreshSettings, races with more settings) had no script:
-- their list never opened (Maitre, 23/12/2026 03:16); every row is wired here, whenever made
wireRow = function(row)
	local b, i = row.button, row.i
	-- a name cut even at the smallest font: whole in the tooltip (settings.fitBox)
	b:SetScript("OnEnter", function(self)
		self.hovered = true
		paintDropdown(row)
		if row.fullName then
			showTip(self, row.fullName, "BOTTOM", "TOP", 0, 4)
			row.tipShown = true
		end
	end)
	b:SetScript("OnLeave", function(self)
		self.hovered = nil
		paintDropdown(row)
		if row.tipShown then
			row.tipShown = nil
			GlueTooltip:Hide()
		end
	end)
	b:SetScript("OnMouseDown", function(self) self.down = true; paintDropdown(row) end)
	b:SetScript("OnMouseUp", function(self) self.down = nil; paintDropdown(row) end)
	b:SetScript("OnHide", function(self) self.hovered, self.down = nil, nil end)
	b:SetScript("OnClick", function()
		if isOpen and isOpen.row == row then
			closeMenu(false)
		else
			closeMenu(false)
			openMenu(row)
		end
	end)
	-- Mouse wheel on the box: down selects the next choice
	b:SetScript("OnMouseWheel", function(_, direction)
		closeMenu(false)
		stepSetting(i, direction >= 0)
		refreshSettings(i)
	end)
end
for _, row in ipairs(rows) do
	wireRow(row)
end

-- Setting names are the client's (CharacterCreate_OnLoad and
-- CharacterCreate_UpdateHairCustomization); in mode 2, the choice number.
-- All lists are recomputed each time: without the engine this is instant.
-- Modern models: the list scrolls with the wheel over the panel or its bar (MinimalScrollBar)
local settingsBar = G.MinimalBar(settings)
-- inside the panel's frame: from 12 to 4 left of its right edge (container -10 - 2), between the
-- rows' arrows and the bronze border; at +14 it hung outside the frame (Maitre, 24/12/2026)
settingsBar:SetPoint("TOPLEFT", settings, "TOPRIGHT", -2, -ROW_H)
settingsBar:SetPoint("BOTTOMLEFT", settings, "BOTTOMRIGHT", -2, 0)
settingsBar.step = 1
settingsBar.whole = true
settingsBar.hideIfUnneeded = true
settingsBar:Hide()
settingsBar.onScroll = function(position)
	if modern and modern.offset ~= position then
		closeMenu(false)
		modern.offset, modern.anchor = position, nil
		refreshSettings()
	end
end
settings:EnableMouseWheel(true)
settings:SetScript("OnMouseWheel", function(_, direction)
	if modern and settingsBar:IsShown() then
		settingsBar:MoveTo(settingsBar.position - direction)
	end
end)
-- The state is read every frame while the settings are shown
settings:SetScript("OnUpdate", function()
	if readLook() then
		refreshSettings()
	end
end)

-- Rows the screen has room for: from the panel's top to above the name field and the buttons
local MODERN_BOTTOM, MODERN_LEAST = 200, 3
local function rowsThatFit()
	local height = root:GetHeight() or 0
	if height <= 0 then
		height = 768
	end
	local room = height - 137 - 80 - 20 - MODERN_BOTTOM
	return math.max(MODERN_LEAST, math.floor((room + ROW_GAP) / (ROW_H + ROW_GAP)))
end

-- Panel sized for n rows (camelot's height for the five 3.3.5 settings)
local function sizeSettings(n, gap)
	settings:SetHeight(n * ROW_H + (n - 1) * ROW_GAP)
	sizeContainer(360, 80 + n * ROW_H + (n - 1) * gap + 20)
end

-- Setting names are the client's (CharacterCreate_OnLoad and
-- CharacterCreate_UpdateHairCustomization); in mode 2, the choice number.
-- All lists are recomputed each time: without the engine this is instant.
-- Modern models: the extension's options, names and choice counts.
refreshSettings = function()
	readLook()
	local names, count
	if modern then
		modern.rows = rowsThatFit()
		local total = #modern.options
		modern.offset = math.max(0, math.min(modern.offset, total - modern.rows))
		count = math.min(total - modern.offset, modern.rows)
		names = {}
		for i = 1, count do
			local name = ModernLook_Option(optionOf(i))
			names[i] = (type(name) == "string" and name ~= "") and name or (OTHER or "")
		end
		settingsBar:Configure(total, modern.rows, modern.offset)
		sizeSettings(math.max(count, 1), ROW_GAP)
	else
		local hair, facialHair = GetHairCustomization(), GetFacialHairCustomization()
		names = {
			CHAR_CUSTOMIZATION1_DESC, CHAR_CUSTOMIZATION2_DESC,
			_G["HAIR_" .. hair .. "_STYLE"], _G["HAIR_" .. hair .. "_COLOR"],
			_G["FACIAL_HAIR_" .. facialHair],
		}
		count = 5
		settingsBar:Hide()
		sizeSettings(5, CAMELOT_GAP)
	end
	for i = 1, count do
		if not rows[i] then
			makeRow(i)
		end
	end
	for i, row in ipairs(rows) do
		G.SetShown(row, i <= count)
	end
	for i = 1, count do
		local row = rows[i]
		local v = index(i)
		if not v then
			lists[i] = nil
		elseif modern then
			-- choices numbered from 1, in the extension's order
			local _, _, choices = ModernLook_Option(optionOf(i))
			lists[i] = {}
			for k = 1, tonumber(choices) or 0 do
				lists[i][k] = k
			end
		elseif not (isOpen and isOpen.row == row) then
			lists[i] = compute(i)
			-- Fallback: the engine value is missing from the computed list
			if not (lists[i] and rank(lists[i], v)) then
				lists[i] = enumerate(i)
			end
		end
		local position = v and lists[i] and rank(lists[i], v)
		local color = position and colorOf(i, v)
		if color then
			row.swatch:SetVertexColor(color[1], color[2], color[3])
		end
		G.SetShown(row.swatch, color)
		G.SetShown(row.glow, color)
		-- Choice name in the box (skin: the swatch takes precedence)
		local name = position and not color and nameOf(i, v)
		if position then
			row.title:SetText(names[i] or "")
			row.number:SetText(position)
			settings.fitBox(row, name or "")
			G.SetShown(row.text, name)
			row.title:Show()
			G.SetShown(row.number, not color and not name)
			row.button:Show()
		else
			settings.fitBox(row, names[i] or "")
			row.text:Show()
			row.title:Hide()
			row.number:Hide()
			row.button:Hide()
		end
		paintDropdown(row)
	end
	forms.update()
end

-- NameChoiceFrame
local nameChoice = CreateFrame("Frame", "ForeverUICharacterCreateNameChoice", character)
nameChoice:SetFrameLevel(character:GetFrameLevel() + 4)
-- Deliberate deviation: at the BOTTOM of the screen (camelot: top) and mirrored:
-- brackets at the bottom, title under the field, dice and field raised
nameChoice:SetPoint("BOTTOM", character, "BOTTOM", 0, 0)
local sizeName = bronzeFrame(nameChoice, { { "heavybronze-horz-cornerbracket-br", "BOTTOMRIGHT" }, { "heavybronze-horz-cornerbracket-bl", "BOTTOMLEFT" } })
-- Deliberate deviation: camelot's 800 holds first and last name; 3.3.5 has only a name:
-- 10 + 48 (dice) + 343 (field) + 48 + 10, the field centered under the title
sizeName(10 + 48 + 343 + 48 + 10, 90)
local nameTitle = nameChoice:CreateFontString(nil, "ARTWORK")
nameTitle:SetFontObject(G.Font("GameFontHighlightLarge2"))
nameTitle:SetPoint("BOTTOM", nameChoice, "BOTTOM", 0, 16)
nameTitle:SetText(NAME)

-- RandomNameButton: the client's random name, when it allows it
local randomName = CreateFrame("Button", "ForeverUICharacterCreateRandomNameButton", nameChoice)
G.SquareIconButton(randomName, "charactercreate-icon-dice", 24, "OVERLAY")
randomName:SetPoint("LEFT", nameChoice, "LEFT", 10, 10)
randomName:SetScript("OnClick", function()
	CharacterCreateNameEdit:SetText(GetRandomName())
	PlaySound("gsCharacterCreationLook")
end)
leftTooltip(randomName, RANDOMIZE)

-- The client's name field, styled as SharedEditBoxTemplate and anchored in the frame
-- (without changing its parent)
local nameField = CharacterCreateNameEdit
nameField:SetBackdrop(nil)
-- Hide only the client's "Name" label: GetRegions also returns the field's own text
for _, r in ipairs({ nameField:GetRegions() }) do
	if r:GetObjectType() == "FontString" and r:GetText() == NAME then
		r:SetAlpha(0)
		r:Hide()
	end
end
local edgeLeft = nameField:CreateTexture(nil, "BACKGROUND")
G.PlaceAtlas(edgeLeft, "common-gray-button-entrybox-left", true)
edgeLeft:SetPoint("LEFT", nameField, "LEFT")
local edgeRight = nameField:CreateTexture(nil, "BACKGROUND")
G.PlaceAtlas(edgeRight, "common-gray-button-entrybox-right", true)
edgeRight:SetPoint("RIGHT", nameField, "RIGHT")
local middleEdge = nameField:CreateTexture(nil, "BACKGROUND")
G.PlaceAtlas(middleEdge, "common-gray-button-entrybox-center")
middleEdge:SetPoint("TOPLEFT", edgeLeft, "TOPRIGHT")
middleEdge:SetPoint("BOTTOMRIGHT", edgeRight, "BOTTOMLEFT")
nameField:SetWidth(343)
nameField:SetHeight(48)
nameField:SetFontObject(G.Font("NumberFont_Shadow_Large"))
nameField:SetJustifyH("CENTER")
nameField:SetTextInsets(0, 0, 0, 0)
nameField:SetFrameLevel(nameChoice:GetFrameLevel() + 2)
nameField:ClearAllPoints()
nameField:SetPoint("LEFT", randomName, "RIGHT", 0, 0)
-- CharacterCreateEditBoxMixin: Escape goes back, Enter goes forward. The field keeps the
-- keyboard focus in step 2 (autoFocus), so Escape first closes an open list, as OnKeyDown does
nameField:SetScript("OnEscapePressed", function()
	if isOpen then
		closeMenu(false)
	else
		backButton:Click()
	end
end)
nameField:SetScript("OnEnterPressed", function() forwardButton:Click() end)

-- SmallButtons: reset, zoom out, zoom in, then the rotation. 3.3.5 has no zoom at creation:
-- wxl-forever-ui gives ForeverUI_SetCreationZoom (0 to 100), which moves the scene's camera
-- toward the character's eyes; without it the zoom buttons stay hidden
local DEFAULT_FACING = -15    -- client's CharacterCreate_OnShow
local smallButtons = CreateFrame("Frame", nil, character)
smallButtons:SetFrameLevel(character:GetFrameLevel() + 4)
smallButtons:SetPoint("TOPLEFT", character, "TOPLEFT", 40, -30)
local sizeSmallButtons = bronzeFrame(smallButtons, {}, 8)
-- HorizontalLayoutFrame: 10, 48 per button with -5 spacing, 30 more before rotation, 10
local SMALL_BUTTONS_X = { 10, 10 + 43, 10 + 86, 10 + 129 + 30, 10 + 172 + 30 }
local SMALL_BUTTONS_NO_ZOOM = { 10, 10 + 43 + 30, 10 + 86 + 30 }

-- Square button in the small-button frame; x: left offset; text: tooltip
local function smallButton(icon, x, text)
	local b = CreateFrame("Button", nil, smallButtons)
	G.SquareIconButton(b, icon, 24, "OVERLAY")
	b:SetPoint("TOPLEFT", smallButtons, "TOPLEFT", x, -10)
	b:SetScript("OnEnter", function(self)
		showTip(self, text, "TOPLEFT", "BOTTOMRIGHT", -5, -5)
	end)
	b:SetScript("OnLeave", function() GlueTooltip:Hide() end)
	return b
end

-- ResetSubjectRotation: back to the default facing in 0.25 s
local resetButton = smallButton("common-icon-undo", SMALL_BUTTONS_X[1], TEXT.RESET_CAMERA)

-- Zoom (CustomizationUI: ZoomCamera, clickAmount 20, holdAmountPerSecond 200, 0 to 100,
-- ZOOM_TIME_SECONDS 0.25; the wheel 20 a notch). Each option zooms by itself: the head for
-- the face's settings, the whole body otherwise (cameraZoomLevel of the categories); back to 0
-- on step 1 and when race or sex changes. At 0 the view is the framing's, unchanged.
local ZOOM_TIME, ZOOM_STEP, ZOOM_PER_SECOND, ZOOM_HEAD = 0.25, 20, 200, 70
local zoom = { now = 0, wanted = 0 }
local zoomer = CreateFrame("Frame", nil, character)
local zoomOut, zoomIn
local function canZoom()
	return ForeverUI_SetCreationZoom ~= nil
end
local function applyZoom(value)
	zoom.now = value
	if canZoom() then
		ForeverUI_SetCreationZoom(value)
	end
	if zoomIn then
		for _, b in ipairs({ { zoomIn, value < 100, "common-icon-zoomin" }, { zoomOut, value > 0, "common-icon-zoomout" } }) do
			if b[2] then b[1]:Enable() else b[1]:Disable() end
			G.PlaceAtlas(b[1].foreverIcon, b[2] and b[3] or (b[3] .. "-disable"))
		end
	end
end
-- to: wanted zoom; time: seconds to get there (0: at once)
local function zoomTo(to, time)
	to = math.max(0, math.min(100, to))
	zoom.wanted, zoom.from, zoom.t, zoom.time = to, zoom.now, 0, time or ZOOM_TIME
	if zoom.time <= 0 or zoom.now == to then
		zoom.from = nil
		applyZoom(to)
		return
	end
	zoomer:SetScript("OnUpdate", function(_, elapsed)
		zoom.t = zoom.t + elapsed
		local p = math.min(1, zoom.t / zoom.time)
		p = p * p * (3 - 2 * p)    -- smooth start and stop
		applyZoom(zoom.from + (zoom.wanted - zoom.from) * p)
		if p >= 1 then
			zoom.from = nil
			zoomer:SetScript("OnUpdate", nil)
		end
	end)
end
local function zoomBy(amount, time)
	zoomTo((zoom.from and zoom.wanted or zoom.now) + amount, time)
end
-- Back to 0 at once (step 1, screen shown or hidden, race or sex changed)
local function resetZoom()
	zoomer:SetScript("OnUpdate", nil)
	zoom.from, zoom.kind = nil, nil
	zoom.wanted = 0
	applyZoom(0)
end
local function zoomButton(icon, x, text, sign)
	local b = smallButton(icon, x, text)
	G.Hook(b, "OnMouseDown", function(self)
		self.held, self.pending = false, 0.25
		self:SetScript("OnUpdate", function(me, elapsed)
			if me.pending then
				me.pending = me.pending - elapsed
				if me.pending >= 0 then
					return
				end
				elapsed = -me.pending
				me.pending = nil
			end
			me.held = true
			zoomBy(sign * ZOOM_PER_SECOND * elapsed, 0)
		end)
	end)
	G.Hook(b, "OnMouseUp", function(self) self.pending = nil; self:SetScript("OnUpdate", nil) end)
	G.Hook(b, "OnHide", function(self) self.pending = nil; self:SetScript("OnUpdate", nil) end)
	b:SetScript("OnClick", function(self)
		PlaySound("igMainMenuOptionCheckBoxOn")
		if not self.held then
			zoomBy(sign * ZOOM_STEP)
		end
	end)
	return b
end
zoomOut = zoomButton("common-icon-zoomout", SMALL_BUTTONS_X[2], TEXT.ZOOM_OUT, -1)
zoomIn = zoomButton("common-icon-zoomin", SMALL_BUTTONS_X[3], TEXT.ZOOM_IN, 1)
-- the wheel over the character (the settings panel and its boxes keep theirs)
character:EnableMouseWheel(true)
character:SetScript("OnMouseWheel", function(_, delta)
	if canZoom() then
		zoomBy(delta > 0 and ZOOM_STEP or -ZOOM_STEP)
	end
end)
-- the place of each small button, with or without the zoom
local function layoutSmallButtons()
	local with = canZoom()
	local x = with and SMALL_BUTTONS_X or SMALL_BUTTONS_NO_ZOOM
	G.SetShown(zoomOut, with)
	G.SetShown(zoomIn, with)
	local order = with and { resetButton, zoomOut, zoomIn, smallButtons.left, smallButtons.right }
		or { resetButton, smallButtons.left, smallButtons.right }
	for k, b in ipairs(order) do
		if b then
			b:ClearAllPoints()
			b:SetPoint("TOPLEFT", smallButtons, "TOPLEFT", x[k], -10)
		end
	end
	sizeSmallButtons(x[#x] + 48 + 10, 10 + 48 + 10)
end

-- Automatic zoom per setting: the head for the face's settings (camelot's categories with a
-- cameraZoomLevel), the whole body for skin, tattoos, body and the others
local HEAD_WORDS = { "visage", "face", "cheveu", "hair", "coiff", "yeux", "eye", "œil", "oeil", "barbe", "beard",
	"pilosit", "moustache", "favoris", "corne", "horn", "oreille", "ear", "dent", "tusk", "défense", "bouche",
	"lèvre", "nez", "sourcil", "brow", "maquillage", "makeup", "piercing", "bijou", "jewel", "cou", "crinière",
	"mane", "museau", "snout", "bec", "plume", "feather", "tête", "head" }
local function headSetting(name)
	name = string.lower(name or "")
	for _, w in ipairs(HEAD_WORDS) do
		if string.find(name, w, 1, true) then
			return true
		end
	end
	return false
end
-- the 3.3.5 settings: skin (1) shows the body, face, hair and facial hair the head
autoZoom = function(i)
	if not canZoom() then
		return
	end
	local head
	if modern then
		local option = modern.options[modern.offset + i]
		head = option and headSetting((ModernLook_Option(option)))
	else
		head = i >= 2
	end
	local kind = head and "head" or "body"
	-- a new kind of setting zooms; the same kind keeps the player's own zoom
	if zoom.kind ~= kind then
		zoom.kind = kind
		zoomTo(head and ZOOM_HEAD or 0)
	end
end
-- race or sex changed: back to the whole character
zoomer.watch = CreateFrame("Frame", nil, character)
zoomer.watch:SetScript("OnUpdate", function()
	local race, sex = GetSelectedRace and GetSelectedRace(), GetSelectedSex and GetSelectedSex()
	if race ~= zoom.race or sex ~= zoom.sex then
		zoom.race, zoom.sex = race, sex
		if zoom.now ~= 0 or zoom.from then
			resetZoom()
		end
		zoom.kind = nil
	end
end)
resetButton:SetScript("OnClick", function(self)
	PlaySound("igMainMenuOptionCheckBoxOn")
	local origin, t = GetCharacterCreateFacing(), 0
	local gap = ((DEFAULT_FACING - origin + 180) % 360) - 180
	self:SetScript("OnUpdate", function(me, elapsed)
		t = t + elapsed
		local p = math.min(1, t / 0.25)
		SetCharacterCreateFacing(origin + gap * p)
		if p >= 1 then
			me:SetScript("OnUpdate", nil)
		end
	end)
end)

-- CustomizationClickOrHoldButton: a click turns by step, holding over 0.25 s turns by
-- perSecond degrees per second
local function rotate(b, step, perSecond)
	G.Hook(b, "OnMouseDown", function(self)
		self.held = false
		self.pending = 0.25
		self:SetScript("OnUpdate", function(me, elapsed)
			if me.pending then
				me.pending = me.pending - elapsed
				if me.pending >= 0 then
					return
				end
				elapsed = elapsed + me.pending
				me.pending = nil
			end
			me.held = true
			SetCharacterCreateFacing(GetCharacterCreateFacing() + perSecond * elapsed)
		end)
	end)
	G.Hook(b, "OnMouseUp", function(self)
		self.pending = nil
		self:SetScript("OnUpdate", nil)
	end)
	G.Hook(b, "OnHide", function(self)
		self.pending = nil
		self:SetScript("OnUpdate", nil)
	end)
	b:SetScript("OnClick", function(self)
		PlaySound("igMainMenuOptionCheckBoxOn")
		if not self.held then
			SetCharacterCreateFacing(GetCharacterCreateFacing() + step)
		end
	end)
end
smallButtons.left = smallButton("common-icon-rotateleft", SMALL_BUTTONS_X[4], TEXT.ROTATE_LEFT)
smallButtons.right = smallButton("common-icon-rotateright", SMALL_BUTTONS_X[5], TEXT.ROTATE_RIGHT)
rotate(smallButtons.left, -10, -100)
rotate(smallButtons.right, 10, 100)
layoutSmallButtons()

-- ------------------------------------------------------------ Steps

-- Client elements camelot does not have; its race, class and sex buttons, hidden with
-- their panel, stay clickable through :Click()
local CLIENT_HIDDEN = {
	CharacterCreateWoWLogo, CharacterCreateCharacterRace, CharacterCreateCharacterClass,
	CharacterCreateConfigurationFrame, CharacterCreateRandomName,
	CharacterCreateRotateLeft, CharacterCreateRotateRight, CharCreateOkayButton, CharCreateBackButton,
}

-- Fade of the bottom vignette (FadeOut / FadeIn, 0.25 s)
local function fadeTo(to)
	state.fade = { origin = backgroundBottom:GetAlpha(), to = to, t = 0 }
	root:SetScript("OnUpdate", function(_, elapsed)
		local f = state.fade
		f.t = f.t + elapsed
		local p = math.min(1, f.t / 0.25)
		backgroundBottom:SetAlpha(f.origin + (f.to - f.origin) * p)
		if p >= 1 then
			root:SetScript("OnUpdate", nil)
		end
	end)
end

-- Switches step; mode: 1 race and class, 2 customization
local function showMode(mode)
	local forward = state.mode
	state.mode = mode
	local one = (mode == 1)
	forgetMenu()
	for _, f in ipairs(CLIENT_HIDDEN) do
		f:Hide()
	end
	G.SetShown(raceClass, one)
	for _, f in ipairs(FRAME_BOXES) do
		G.SetShown(f, one)
	end
	G.SetShown(character, not one)
	if one or forward ~= mode then
		resetZoom()
	end
	if forward ~= mode then
		dressButton.forPage(mode)
		if one then
			forms.reset()
		end
	end
	G.SetShown(CharacterCreateNameEdit, not one)
	G.SetShown(randomName, ALLOW_RANDOM_NAME_BUTTON and true or false)
	if one then
		CharacterCreateNameEdit:ClearFocus()
	else
		-- arriving at the page: the list from its top
		if modern and forward ~= mode then
			modern.offset, modern.anchor = 0, nil
		end
		refreshSettings()
	end
	forms.update()
	setNavText(backButton, BACK)
	setNavText(forwardButton, one and TEXT.CUSTOMIZE or TEXT.FINISH)
	if forward ~= mode then
		fadeTo(one and (state.backgroundAlpha or 1) or 0)
	end
	-- the other step's blocks may need more room; the scale never grows back meanwhile
	G.Rescale()
end

-- NavBack / NavForward
backButton:SetScript("OnClick", function()
	PlaySound("igMainMenuOptionCheckBoxOn")
	if state.mode == 1 then
		CharacterCreate_Back()
	else
		PlaySound("gsCharacterCreationCancel")
		showMode(1)
	end
end)
forwardButton:SetScript("OnClick", function()
	PlaySound("igMainMenuOptionCheckBoxOn")
	if state.mode == 1 then
		PlaySound("gsCharacterSelectionCreateNew")
		showMode(2)
	else
		CharacterCreate_Okay()
	end
end)

-- camelot OnKeyDown: Escape goes back, Enter goes forward
CharacterCreate:SetScript("OnKeyDown", function(_, pressedKey)
	if pressedKey == "ESCAPE" and isOpen then
		closeMenu(false)
	elseif pressedKey == "ESCAPE" then
		backButton:Click()
	elseif pressedKey == "ENTER" then
		forwardButton:Click()
	elseif pressedKey == "PRINTSCREEN" then
		Screenshot()
	end
end)

-- ------------------------------------------------------------ After the client

G.HookFunction("CharacterChangeFixup", refresh)
G.Hook(CharacterCreate, "OnShow", function()
	openLook()
	dressButton.undressed = nil   -- ModernLook_Open dressed the character
	updateDressButton()
	layoutSmallButtons()
	resetZoom()
	placeEdges()
	state.mode = 0
	refresh()
	showMode(1)
	backgroundBottom:SetAlpha(state.backgroundAlpha or 1)
	root:SetScript("OnUpdate", nil)
	-- Column and class positions can be read only once laid out, so refresh again
	refresh()
end)

-- The extension's session ends with the screen: after CreateCharacter, never before
G.Hook(CharacterCreate, "OnHide", function()
	closeMenu(false)
	forms.reset()
	closeLook()
	resetZoom()
end)

-- ------------------------------------------------------------ Short screens

-- Blocks kept apart on a short screen, step by step (G.FitOnShow, after the OnShow above);
-- the race buttons and the class bar follow the area's new size
G.FitOnShow(CharacterCreate, function()
	return {
		{ COLUMNS.Alliance, COLUMNS.Horde, body, classes, factionFrameBox, raceFrameBox, classFrameBox, backButton, forwardButton },
		{ container, nameChoice, smallButtons, backButton, forwardButton },
	}
end, refresh)
