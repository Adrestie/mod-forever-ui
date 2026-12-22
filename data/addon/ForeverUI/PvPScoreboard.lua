-- ForeverUI: camelot's battleground scoreboard and end-of-match screen (blizzard_pvpmatch,
-- [Game] PVPMatchScoreboard.xml and PVPMatchResults.xml, 1.60.1.71542) over WotLK's
-- WorldStateScoreFrame, which stays the frame: its columns, sorting, rows, scrolling, AFK report,
-- Leave button and timer are the client's. 3.3.5 has one frame for both camelot screens; it keeps
-- its own width (one column per statistic of the battleground).
-- Kept from camelot: ButtonFrameTemplateNoPortrait metal and top streaks, the map name as title
-- (the outcome once the match is over), UI-Character-Info-Stat-BG over the content, the
-- UI-Character-Info-Stat-StoneBG3 band behind the column headers (3, -3 in the content,
-- stretched 26 past its right edge), the rows' WorldStateFinalScore-Highlight in faction colors
-- (camelot's PVPTableRowTemplate uses the same file), the bottom tabs and KILLS over the
-- honorable kills column.
-- Not kept: camelot's PvP rank column (3.3.5 returns rank 0 for everyone), its tab counts
-- (3.3.5 writes the counts under the rows) and its 1024 fixed width.
-- The stone band is not on our 70450 character sheet sheet: it comes cut from 71542's
-- (paperdollinfopart1c60, 706 x 421, 233 x 60) as pvpmatch\ui-character-info-stat-stonebg3.

local ForeverUI = ForeverUI or {}
_G.ForeverUI = ForeverUI

local Tpl = ForeverUI.Templates

local P = {}
ForeverUI.PvPScoreboard = P

local SEP = string.char(92)
local STONE = "interface" .. SEP .. "ForeverUI" .. SEP .. "pvpmatch" .. SEP .. "ui-character-info-stat-stonebg3"

-- Measures in the client's frame (640 x 512 by default, anchored CENTER 55, 0).
local N = {
	-- the visible window, inside the client's hit rectangle (right 110 and bottom 70 are free)
	window = { 9, -14, -110, 70 },
	content = { 8, -23, -2, 5 },          -- camelot Content (8, -23) / (0, 5)
	band = { 3, -3, 26, 47 },             -- ScrollCategories: x, y, past the right, height
	stone = { 233 / 256, 60 / 64 },       -- the cut image in its 256 x 64 file
	shift = 9,                            -- headers and rows lowered into the band
	classY = -48, firstRowY = -78, scrollY = -76,
	height = 512,
	-- PanelTabButtonTemplate pieces (as Social.lua): active / inactive left, right
	tab = { activeLeft = -1, activeRight = 8, left = -3, right = 7, activeH = 42, h = 36,
		textSelected = -3, text = 2 },
	levels = { title = 10 },
}

local TAB_ART = {
	activeLeft = "uiframe-activetab-left", activeMiddle = "_uiframe-activetab-center", activeRight = "uiframe-activetab-right",
	left = "uiframe-tab-left-c60", middle = "_uiframe-tab-center-c60", right = "uiframe-tab-right-c60",
}

local CLIENT_ART = {
	"WorldStateScoreFrameTopLeft", "WorldStateScoreFrameTopRight", "WorldStateScoreFrameTop",
	"WorldStateScoreFrameBottomLeft", "WorldStateScoreFrameBottomRight", "WorldStateScoreFrameBottom",
	"WorldStateScoreFrameTopBackground", "WorldStateScoreWinnerFrameLeft", "WorldStateScoreWinnerFrameRight",
}

local function place(r, ...)
	r:ClearAllPoints()
	r:SetPoint(...)
end

-- ------------------------------------------------------------ Tabs

-- The client's six tab textures take camelot's pieces: its Left / Middle / Right are the
-- inactive tab, the ...Disabled ones the selected tab (PanelTemplates_SelectTab shows them).
local function skinTab(b)
	local name, T = b:GetName(), N.tab
	local function piece(suffix, atlas, point, x, h)
		local t = _G[name .. suffix]
		if not t then return nil end
		ForeverUI.SetAtlas(t, atlas)
		t:SetHeight(h)
		if point then place(t, point, b, point, x, 0) end
		return t
	end
	local g = piece("Left", TAB_ART.left, "TOPLEFT", T.left, T.h)
	local d = piece("Right", TAB_ART.right, "TOPRIGHT", T.right, T.h)
	local m = piece("Middle", TAB_ART.middle, nil, 0, T.h)
	m:ClearAllPoints()
	m:SetPoint("TOPLEFT", g, "TOPRIGHT")
	m:SetPoint("BOTTOMRIGHT", d, "BOTTOMLEFT")
	local ag = piece("LeftDisabled", TAB_ART.activeLeft, "TOPLEFT", T.activeLeft, T.activeH)
	local ad = piece("RightDisabled", TAB_ART.activeRight, "TOPRIGHT", T.activeRight, T.activeH)
	local am = piece("MiddleDisabled", TAB_ART.activeMiddle, nil, 0, T.activeH)
	am:ClearAllPoints()
	am:SetPoint("TOPLEFT", ag, "TOPRIGHT")
	am:SetPoint("BOTTOMRIGHT", ad, "BOTTOMLEFT")
	-- highlight: the inactive art in ADD at 0.4, over the whole tab
	local h = _G[name .. "HighlightTexture"]
	if h then
		ForeverUI.SetAtlas(h, TAB_ART.middle, true)
		h:SetBlendMode("ADD")
		h:SetAlpha(0.4)
		h:ClearAllPoints()
		h:SetPoint("TOPLEFT", g, "TOPLEFT")
		h:SetPoint("BOTTOMRIGHT", d, "BOTTOMRIGHT")
	end
end

-- Text lowered on the selected tab, raised on the others (SetTabSelected)
function P.UpdateTabs()
	local f = WorldStateScoreFrame
	for i = 1, 3 do
		local b = _G["WorldStateScoreFrameTab" .. i]
		local fs = b and b:GetFontString()
		if fs then
			local selected = (f.selectedTab or 1) == i
			fs:ClearAllPoints()
			fs:SetPoint("CENTER", b, "CENTER", 0, selected and N.tab.textSelected or N.tab.text)
		end
	end
end

-- ------------------------------------------------------------ After each update

-- Title: the map name; the outcome (the client's winner text and color) once there is one.
-- Honorable kills header: KILLS, as camelot (GetHonorableKillsHeaderTextID).
function P.After()
	local skin = WorldStateScoreFrame.foreverSkin
	if not skin then return end
	local map = GetRealZoneText and GetRealZoneText()
	if not map or map == "" then map = GetZoneText and GetZoneText() or "" end
	skin.title:SetText(map)
	Tpl.SetShown(skin.title, not WorldStateScoreWinnerFrame:IsShown())
	if KILLS and WorldStateScoreFrameHKText then
		WorldStateScoreFrameHKText:SetText(KILLS)
	end
	P.UpdateTabs()
end

-- ------------------------------------------------------------ Skin

function P.Skin()
	local f = WorldStateScoreFrame
	if not f or f.foreverSkin then return end
	for _, name in ipairs(CLIENT_ART) do
		local t = _G[name]
		if t then
			t:SetTexture(nil)
			t:Hide()
		end
	end
	f:SetHeight(N.height + N.shift)
	-- the window's rectangle; its art is regions of the client's frame, under its texts
	local W = N.window
	local rect = CreateFrame("Frame", nil, f)
	rect:SetPoint("TOPLEFT", f, "TOPLEFT", W[1], W[2])
	rect:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", W[3], W[4])
	f:SetHitRectInsets(W[1], -W[3], -W[2], W[4])
	local background = f:CreateTexture(nil, "BACKGROUND")
	background:SetTexture(0, 0, 0, 0.8)
	background:SetPoint("TOPLEFT", rect, "TOPLEFT", 7, -21)
	background:SetPoint("BOTTOMRIGHT", rect, "BOTTOMRIGHT", -2, 2)
	local stripes = f:CreateTexture(nil, "BORDER")
	Tpl.Place(stripes, "_ui-frame-toptilestreaks", true)
	stripes:SetPoint("TOPLEFT", rect, "TOPLEFT", 6, -21)
	stripes:SetPoint("TOPRIGHT", rect, "TOPRIGHT", -2, -21)
	local metal = Tpl.NineSlice(f, "ButtonFrameTemplateNoPortrait", rect, "OVERLAY")
	-- content: the stat background, the stone band of the headers
	local C = N.content
	local content = CreateFrame("Frame", nil, f)
	content:SetPoint("TOPLEFT", rect, "TOPLEFT", C[1], C[2])
	content:SetPoint("BOTTOMRIGHT", rect, "BOTTOMRIGHT", C[3], C[4])
	local statBackground = f:CreateTexture(nil, "BORDER")
	ForeverUI.SetAtlas(statBackground, "ui-character-info-stat-bg")
	statBackground:SetAllPoints(content)
	local B = N.band
	local band = f:CreateTexture(nil, "ARTWORK")
	band:SetTexture(STONE)
	band:SetTexCoord(0, N.stone[1], 0, N.stone[2])
	band:SetHeight(B[4])
	band:SetPoint("TOPLEFT", content, "TOPLEFT", B[1], B[2])
	band:SetPoint("TOPRIGHT", content, "TOPRIGHT", B[3] - 30, B[2])
	-- headers and rows lowered into the band; the bar follows
	place(WorldStateScoreFrameClass, "TOPLEFT", f, "TOPLEFT", 18, N.classY - N.shift)
	place(WorldStateScoreButton1, "TOPLEFT", f, "TOPLEFT", 17, N.firstRowY - N.shift)
	place(WorldStateScoreScrollFrame, "TOPRIGHT", f, "TOPRIGHT", -148, N.scrollY - N.shift)
	for _, r in ipairs({ WorldStateScoreScrollFrame:GetRegions() }) do
		if r:GetObjectType() == "Texture" then
			r:SetTexture(nil)
			r:Hide()
		end
	end
	local bar = Tpl.Bar(_G["WorldStateScoreScrollFrameScrollBar"])
	-- title above the metal (TitleContainer); the client's label and winner banner go into it
	local container = CreateFrame("Frame", nil, f)
	container:SetFrameLevel(f:GetFrameLevel() + N.levels.title)
	container:SetHeight(20)
	container:SetPoint("TOPLEFT", rect, "TOPLEFT", 0, -1)
	container:SetPoint("TOPRIGHT", rect, "TOPRIGHT", 0, -1)
	local title = container:CreateFontString(nil, "OVERLAY", "GameFontNormal")
	title:SetPoint("TOP", container, "TOP", 0, -5)
	title:SetPoint("LEFT", container, "LEFT")
	title:SetPoint("RIGHT", container, "RIGHT")
	WorldStateScoreFrameLabel:SetAlpha(0)
	WorldStateScoreWinnerFrame:ClearAllPoints()
	WorldStateScoreWinnerFrame:SetPoint("TOPLEFT", container, "TOPLEFT", 24, -2)
	WorldStateScoreWinnerFrame:SetPoint("TOPRIGHT", container, "TOPRIGHT", -24, -2)
	WorldStateScoreWinnerFrame:SetFrameLevel(f:GetFrameLevel() + N.levels.title + 1)
	if WorldStateScoreWinnerFrameText then
		WorldStateScoreWinnerFrameText:SetFontObject(GameFontNormal)
		WorldStateScoreWinnerFrameText:SetShadowOffset(1, -1)
	end
	Tpl.CloseButton(WorldStateScoreFrameCloseButton, rect)
	WorldStateScoreFrameCloseButton:SetFrameLevel(f:GetFrameLevel() + N.levels.title + 2)
	Tpl.PanelButton(WorldStateScoreFrameLeaveButton)
	for i = 1, 3 do
		local b = _G["WorldStateScoreFrameTab" .. i]
		if b then skinTab(b) end
	end
	f.foreverSkin = { rect = rect, background = background, stripes = stripes, metal = metal,
		content = content, statBackground = statBackground, band = band, title = title,
		container = container, bar = bar }
	hooksecurefunc("WorldStateScoreFrame_Update", P.After)
	hooksecurefunc("PanelTemplates_UpdateTabs", function(frame)
		if frame == f then P.UpdateTabs() end
	end)
	f:HookScript("OnShow", P.After)
	P.After()
end

P.Skin()
