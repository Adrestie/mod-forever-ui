-- ForeverUI: the "Rendu" tab of the Video window, and the client controls it hides.
-- The tab lists, by group, the settings graphics extensions publish (include/ForeverSettings.h,
-- read through wxl-forever-ui's ForeverUI_Setting* functions), plus the client's frame rate
-- limits (maxFPS, maxFPSBk). Nothing about an extension is written here: labels, groups,
-- bounds, dependencies and statuses come from the extension; an absent one does not show.
-- Opening the window changes nothing; OK saves; Cancel puts back what was read at opening
-- (and, after a setting marked DERIVED, every Video CVar); "Valeurs par défaut" sets each
-- setting's default except DERIVED ones.
-- Hidden (Maitre, 24/12/2026), values unchanged: the Stereo and Voice panels, multisampling,
-- texture filtering, and the client's Quality slider while forever.settings.image is there.

local ForeverUI = ForeverUI or {}
_G.ForeverUI = ForeverUI

local L = ForeverUI.L
local Settings = ForeverUI.Settings
if not (VideoOptionsFrame and VideoOptionsFramePanelContainer) then return end

local R = { exts = { "image", "fog", "couleurs" }, comma = { frFR = true, deDE = true, esES = true, esMX = true, ruRU = true } }
ForeverUI.Rendu = R

-- Numbers kept in a table: Lua 5.1 allows at most 60 upvalues per function.
-- Columns are computed from the real width of the scrolled area (layout): labels from labelX,
-- controls from one left edge for checkboxes, sliders and dropdowns, pad short of the right edge.
local N = { row = 30, head = 26, labelX = 14, gap = 16, pad = 8, valueGap = 8, sliderMin = 90, check = 26,
	menuEdge = 16, menuRight = 17, menuText = 13, top = -58, bottom = 14, right = -30, watch = 0.25,
	maxFPS = 200, fpsStep = 5, shadowMax = 5 }

local TYPE_BOOL, TYPE_FLOAT, TYPE_INT, TYPE_LIST = 0, 1, 2, 3

-- ------------------------------------------------------------ Client controls hidden

-- Removes control from panel.controls: OK, Cancel, Default and Refresh then never touch it.
local function forget(panel, control)
	if not (panel and panel.controls and control) then return end
	for i = #panel.controls, 1, -1 do
		if panel.controls[i] == control then table.remove(panel.controls, i) end
	end
end

-- Removes a panel from its window's category list (its button, and OK / Cancel / Default).
local function dropCategory(frame, panel)
	if not (frame and frame.categoryList and panel) then return end
	for i = #frame.categoryList, 1, -1 do
		if frame.categoryList[i] == panel then table.remove(frame.categoryList, i) end
	end
	panel:Hide()
end

-- The client's "default" of a panel restores engine defaults for whole groups of CVars
-- (RestoreVideoResolutionDefaults, RestoreVideoEffectsDefaults): keep the hidden ones.
local function keepOnDefault(panel, cvars)
	if not (panel and panel.default) then return end
	local original = panel.default
	panel.default = function(self, ...)
		local kept = {}
		for _, c in ipairs(cvars) do kept[c] = GetCVar(c) end
		original(self, ...)
		for _, c in ipairs(cvars) do
			if kept[c] ~= nil and GetCVar(c) ~= kept[c] then SetCVar(c, kept[c]) end
		end
	end
end

R.hiddenCVars = { "gxMultisample", "textureFilteringMode" }
dropCategory(VideoOptionsFrame, VideoOptionsStereoPanel)
dropCategory(AudioOptionsFrame, AudioOptionsVoicePanel)
local multisample = VideoOptionsResolutionPanelMultiSampleDropDown
if multisample then
	multisample:Hide()
	forget(VideoOptionsResolutionPanel, multisample)
end
local filtering = VideoOptionsEffectsPanelTextureFiltering
if filtering then
	filtering:Hide()
	forget(VideoOptionsEffectsPanel, filtering)
	-- the slider under it takes its place
	local weather = VideoOptionsEffectsPanelWeatherIntensity
	if weather and VideoOptionsEffectsPanelTextureResolution then
		weather:ClearAllPoints()
		weather:SetPoint("TOPLEFT", VideoOptionsEffectsPanelTextureResolution, "BOTTOMLEFT", 0, -24)
	end
end
keepOnDefault(VideoOptionsResolutionPanel, R.hiddenCVars)
keepOnDefault(VideoOptionsEffectsPanel, R.hiddenCVars)

-- Shadow quality up to 5 (the terrain and soft shadows of wxl-forever-fog ask for it): with the
-- client's 0-4, a 5 read at opening was clamped to 4 and written back on OK.
local shadow = VideoOptionsEffectsPanelShadowQuality
if shadow then
	shadow:SetMinMaxValues(0, N.shadowMax)
	if EffectsPanelOptions and EffectsPanelOptions.extShadowQuality then
		EffectsPanelOptions.extShadowQuality.maxValue = N.shadowMax
	end
end

-- The client's Quality slider (1 to 6) gives way to the image extension's general quality: it
-- would bring the shadows back from 5 to 4. Without that extension it stays.
local function qualitySliderFor(imageThere)
	local q = VideoOptionsEffectsPanelQualitySlider
	if not q then return end
	local panel = VideoOptionsEffectsPanel
	if imageThere then
		if q:IsShown() then q:Hide() end
		forget(panel, q)
		R.qualityHidden = true
	elseif R.qualityHidden then
		q:Show()
		if panel and panel.controls then table.insert(panel.controls, q) end
		R.qualityHidden = nil
	end
	local label = VideoOptionsEffectsPanelQuality
	if label then
		if imageThere then label:Hide() else label:Show() end
	end
end

-- ------------------------------------------------------------ Settings, read

-- Every shown setting, in order: the extensions' (level MAIN), then the frame rate limits.
local function collect()
	local list, imageThere = {}, false
	local read = _G.ForeverUI_Setting
	for _, ext in ipairs(read and R.exts or {}) do
		local title, count = nil, 0
		if _G.ForeverUI_SettingsInfo then title, count = ForeverUI_SettingsInfo(ext) end
		if title then
			if ext == "image" then imageThere = true end
			for i = 1, count or 0 do
				local key, label, tip, kind, min, max, step, def, value, restart, _, group, level, needs, derived, status, choices = read(ext, i)
				if key and level == 0 then
					local e = { ext = ext, index = i, key = key, label = label, tip = tip, kind = kind, min = min,
						max = max, step = step, def = def, value = value, restart = restart, group = group or title,
						needs = needs, derived = derived and true or nil, status = status, choices = {} }
					for n = 1, choices or 0 do e.choices[n] = ForeverUI_SettingChoice(ext, i, n) or tostring(n) end
					list[#list + 1] = e
				end
			end
		end
	end
	for _, c in ipairs({ { "maxFPS", L.RENDER_MAX_FPS, L.RENDER_MAX_FPS_TIP }, { "maxFPSBk", L.RENDER_MAX_FPS_BK, L.RENDER_MAX_FPS_BK_TIP } }) do
		list[#list + 1] = { cvar = c[1], key = c[1], label = c[2], tip = c[3], kind = TYPE_INT, min = 0, max = N.maxFPS,
			step = N.fpsStep, def = tonumber(GetCVarDefault and GetCVarDefault(c[1])) or 0,
			value = tonumber(GetCVar(c[1])) or 0, restart = 0, group = L.RENDER_FPS_GROUP, choices = {} }
	end
	return list, imageThere
end

-- Fresh value of e, without writing anything.
local function current(e)
	if e.cvar then return tonumber(GetCVar(e.cvar)) or 0 end
	local _, _, _, _, _, _, _, _, value, _, _, _, _, _, _, status = ForeverUI_Setting(e.ext, e.index)
	e.status = status
	return value or e.value
end

-- ------------------------------------------------------------ The panel

local panel = CreateFrame("Frame", "ForeverUIVideoOptionsRenduPanel", VideoOptionsFramePanelContainer)
panel.name = L.RENDER_TAB
panel:Hide()
panel:SetAllPoints(VideoOptionsFramePanelContainer)
R.panel = panel
local title = panel:CreateFontString(nil, "ARTWORK", "GameFontNormalLarge")
title:SetPoint("TOPLEFT", panel, "TOPLEFT", 16, -16)
title:SetText(L.RENDER_TAB)
local subtitle = panel:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall")
subtitle:SetPoint("TOPLEFT", title, "BOTTOMLEFT", 0, -8)
subtitle:SetPoint("RIGHT", panel, "RIGHT", -32, 0)
subtitle:SetJustifyH("LEFT")
subtitle:SetText(L.RENDER_SUBTITLE)

local scroll = CreateFrame("ScrollFrame", "ForeverUIVideoOptionsRenduScroll", panel)
scroll:SetPoint("TOPLEFT", panel, "TOPLEFT", 4, N.top)
scroll:SetPoint("BOTTOMRIGHT", panel, "BOTTOMRIGHT", N.right, N.bottom)
local content = CreateFrame("Frame", "ForeverUIVideoOptionsRenduContent", scroll)
content:SetWidth(1)
content:SetHeight(1)
scroll:SetScrollChild(content)
R.scroll, R.content = scroll, content

-- the scroll bar moves by whole rows (ScrollBar.lua rounds every offset)
local bar = ForeverUI.CreateScrollBar("ForeverUIVideoOptionsRenduScrollBar", panel, scroll)
local clipRows
bar.onScroll = function(offset)
	if CloseDropDownMenus then CloseDropDownMenus() end
	scroll:SetVerticalScroll(offset * N.row)
	clipRows()
end
scroll:EnableMouseWheel(true)
scroll:SetScript("OnMouseWheel", function(_, delta)
	if bar:IsShown() then bar:MoveTo(bar.offset - delta) end
end)
R.bar = bar

-- measures texts in the fonts of the rows
local measure = panel:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall")
measure:Hide()
local function textWidth(text, font)
	measure:SetFontObject(font)
	measure:SetText(text or "")
	return measure:GetStringWidth() or 0
end

local empty = panel:CreateFontString(nil, "ARTWORK", "GameFontDisableSmall")
empty:SetPoint("BOTTOMLEFT", panel, "BOTTOMLEFT", 16, 16)
empty:SetText(L.RENDER_EMPTY)

-- ------------------------------------------------------------ Rows

R.rows, R.entries, R.byKey = {}, {}, {}
local updating = false

local function snap(e, v)
	if e.kind == TYPE_BOOL then return (v and v ~= 0) and 1 or 0 end
	local step = (e.step and e.step > 0) and e.step or 1
	v = e.min + math.floor((v - e.min) / step + 0.5) * step
	if v < e.min then v = e.min elseif v > e.max then v = e.max end
	return v
end

local function valueText(e, v)
	if e.cvar and v == 0 then return L.RENDER_NO_LIMIT end
	if e.kind == TYPE_INT then return tostring(math.floor(v + 0.5)) end
	-- decimal comma where the language writes one (the client's own sliders show no decimals)
	local text = string.format("%.2f", v)
	if R.comma[GetLocale and GetLocale() or ""] then text = string.gsub(text, "%.", ",") end
	return text
end

local readAll

-- Writes e = v: through the extension (which bounds it), or the CVar.
local function write(e, v)
	if e.cvar then
		SetCVar(e.cvar, v)
		e.value = tonumber(GetCVar(e.cvar)) or v
	else
		local _, kept = ForeverUI_SetSetting(e.ext, e.key, v)
		e.value = kept or v
		R.dirty[e.ext] = true
		if e.derived then R.derivedChanged = true end
	end
	if e.derived then
		readAll(true)
	else
		R.paint()
	end
end
R.write = write

local function showTip(row)
	local e = row.entry
	GameTooltip:SetOwner(row, "ANCHOR_RIGHT")
	GameTooltip:SetText(e.label, 1, 1, 1)
	if e.tip then GameTooltip:AddLine(e.tip, nil, nil, nil, true) end
	if e.status then GameTooltip:AddLine(e.status, 1, 0.25, 0.25, true) end
	local need = e.needs and R.byKey[e.ext .. "." .. e.needs]
	if need and (need.value or 0) == 0 then GameTooltip:AddLine(string.format(L.RENDER_NEEDS, need.label), 0.6, 0.6, 0.6, true) end
	if e.restart == 1 and OPTION_LOGOUT_REQUIREMENT then GameTooltip:AddLine(OPTION_LOGOUT_REQUIREMENT, 1, 0.82, 0, true) end
	if e.restart == 2 and OPTION_RESTART_REQUIREMENT then GameTooltip:AddLine(OPTION_RESTART_REQUIREMENT, 1, 0.82, 0, true) end
	GameTooltip:Show()
end

local function newRow(i)
	local row = CreateFrame("Frame", "ForeverUIVideoOptionsRenduRow" .. i, content)
	row:SetHeight(N.row)
	row:SetPoint("RIGHT", scroll, "RIGHT", 0, 0)
	row:EnableMouse(true)
	row:SetScript("OnEnter", function(self) if self.entry and self.entry.kind then showTip(self) end end)
	row:SetScript("OnLeave", function() GameTooltip:Hide() end)
	row.label = row:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall")
	row.label:SetPoint("LEFT", row, "LEFT", N.labelX, 0)
	row.label:SetJustifyH("LEFT")
	-- a label too long for its column goes on two lines
	row.label:SetHeight(N.row)
	row.head = row:CreateFontString(nil, "ARTWORK", "GameFontNormal")
	row.head:SetPoint("BOTTOMLEFT", row, "BOTTOMLEFT", 4, 4)

	local check = CreateFrame("CheckButton", row:GetName() .. "Check", row)
	check:SetWidth(26)
	check:SetHeight(26)
	check:SetScript("OnClick", function(self)
		if updating then return end
		write(row.entry, self:GetChecked() and 1 or 0)
	end)
	check:SetScript("OnEnter", function() showTip(row) end)
	check:SetScript("OnLeave", function() GameTooltip:Hide() end)
	if Settings then Settings.Checkbox(check) end
	row.check = check

	local slider = CreateFrame("Slider", row:GetName() .. "Slider", row)
	slider:SetOrientation("HORIZONTAL")
	slider:SetHeight(17)
	slider:EnableMouse(true)
	slider:SetScript("OnValueChanged", function(self, v)
		if updating then return end
		local e = row.entry
		local s = snap(e, v)
		row.value:SetText(valueText(e, s))
		if s ~= e.value then write(e, s) end
	end)
	slider:SetScript("OnEnter", function() showTip(row) end)
	slider:SetScript("OnLeave", function() GameTooltip:Hide() end)
	if Settings then Settings.Cursor(slider) end
	row.slider = slider
	row.value = row:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall")
	row.value:SetPoint("LEFT", slider, "RIGHT", 10, 0)
	row.value:SetJustifyH("LEFT")

	local menu = CreateFrame("Frame", row:GetName() .. "Menu", row, "UIDropDownMenuTemplate")
	menu.foreverStyle = 2
	if Settings and _G[menu:GetName() .. "Button"] and _G[menu:GetName() .. "Middle"] then Settings.Menu(menu) end
	row.menu = menu
	return row
end

-- Columns from the scrolled area's width: the label column as wide as the longest label, the
-- controls in the rest, at least as wide as the widest choice (with the dropdown's text margins)
-- and as a short slider with its widest value. Labels wrap if both do not fit.
local function columns(entries)
	local width = scroll:GetWidth() or 0
	local label, value, choice = 0, 0, 0
	for _, e in ipairs(entries) do
		label = math.max(label, textWidth(e.label, GameFontHighlightSmall))
		if e.kind == TYPE_LIST then
			for _, c in ipairs(e.choices) do choice = math.max(choice, textWidth(c, GameFontNormalSmall)) end
		elseif e.kind ~= TYPE_BOOL then
			for _, v in ipairs({ e.min, e.max, e.def or e.min, e.value or e.min }) do
				value = math.max(value, textWidth(valueText(e, v), GameFontHighlightSmall))
			end
		end
	end
	value = math.ceil(value) + 2
	local need = math.max(math.ceil(choice) + 2 * N.menuText + 4, N.sliderMin + N.valueGap + value, N.check)
	local right = width - N.pad
	local left = N.labelX + math.ceil(label) + N.gap
	if right - left < need then left = right - need end
	return { left = left, right = right, label = left - N.gap - N.labelX, value = value,
		slider = right - left - N.valueGap - value }
end

-- Puts the label and controls of a row on the columns.
local function place(row, c)
	row.label:SetWidth(c.label)
	row.check:ClearAllPoints()
	row.check:SetPoint("LEFT", row, "LEFT", c.left, 0)
	row.slider:ClearAllPoints()
	row.slider:SetPoint("LEFT", row, "LEFT", c.left, 0)
	row.slider:SetWidth(c.slider)
	row.value:SetWidth(c.value)
	-- the dropdown's button runs from menuEdge after its frame to menuRight before its end
	-- (frame width: UIDropDownMenu_SetWidth's width + 2 x 25), 2 below the frame's top
	-- (Left texture at +17, button at -19 from it): 25 high, it sits 3 under the row's top
	row.menu:ClearAllPoints()
	row.menu:SetPoint("TOPLEFT", row, "TOPLEFT", c.left - N.menuEdge, -1)
	if UIDropDownMenu_SetWidth then UIDropDownMenu_SetWidth(row.menu, c.right - c.left + N.menuEdge + N.menuRight - 50) end
end

-- Only whole rows show (the others would be cut by the scrolled area); dropdowns in the lower
-- half open upward.
function clipRows()
	local offset, visible = bar.offset or 0, R.visible or 0
	for i, row in ipairs(R.rows) do
		if row.inUse then
			local p = i - 1 - offset
			if p >= 0 and p < visible then row:Show() else row:Hide() end
			row.menu.foreverUp = (p >= math.ceil(visible / 2)) or nil
		end
	end
end
R.clipRows = clipRows

-- Draws the rows over R.entries: a heading before each new group.
local function layout()
	local y, k, last = 0, 0, nil
	local lines = {}
	for _, e in ipairs(R.entries) do
		if e.group ~= last then
			lines[#lines + 1] = { headText = e.group }
			last = e.group
		end
		lines[#lines + 1] = e
	end
	local c = columns(R.entries)
	R.columns = c
	for i, line in ipairs(lines) do
		local row = R.rows[i] or newRow(i)
		R.rows[i] = row
		row.inUse = true
		place(row, c)
		row:ClearAllPoints()
		row:SetPoint("TOPLEFT", content, "TOPLEFT", 0, -y)
		row:SetPoint("RIGHT", scroll, "RIGHT", 0, 0)
		row:Show()
		if line.headText then
			row.entry = { }
			row.head:SetText(line.headText)
			row.head:Show()
			row.label:Hide()
			row.check:Hide()
			row.slider:Hide()
			row.value:Hide()
			row.menu:Hide()
		else
			row.entry = line
			row.head:Hide()
			row.label:SetText(line.label)
			row.label:Show()
			row.check:Hide()
			row.slider:Hide()
			row.value:Hide()
			row.menu:Hide()
			if line.kind == TYPE_BOOL then
				row.check:Show()
			elseif line.kind == TYPE_LIST then
				row.menu:Show()
				UIDropDownMenu_Initialize(row.menu, function()
					local e = row.entry
					for n, text in ipairs(e.choices) do
						local info = UIDropDownMenu_CreateInfo and UIDropDownMenu_CreateInfo() or {}
						info.text = text
						info.checked = (e.value == n - 1)
						info.func = function() write(e, n - 1) end
						UIDropDownMenu_AddButton(info)
					end
				end)
			else
				row.slider:Show()
				row.value:Show()
			end
		end
		y = y + N.row
		k = i
	end
	for i = k + 1, #R.rows do R.rows[i].inUse = nil R.rows[i]:Hide() end
	content:SetHeight(math.max(1, y))
	content:SetWidth(math.max(1, (scroll:GetWidth() or 0)))
	-- no extension: only the frame rate limits are listed
	local any = false
	for _, e in ipairs(R.entries) do if e.ext then any = true end end
	if any then empty:Hide() else empty:Show() end
	local visible = math.floor(((scroll:GetHeight() or 0) / N.row) + 0.0001)
	R.visible = visible
	bar:Configure(#lines, visible, math.min(bar.offset or 0, math.max(0, #lines - visible)))
	if #lines > visible then bar:Show() else bar:Hide() end
	scroll:SetVerticalScroll((bar.offset or 0) * N.row)
	clipRows()
end

-- Paints values, greying and statuses, without writing anything.
function R.paint()
	updating = true
	for _, row in ipairs(R.rows) do
		local e = row.entry
		if row.inUse and e and e.kind then
			local need = e.needs and R.byKey[e.ext .. "." .. e.needs]
			local active = not (need and (need.value or 0) == 0)
			local color = e.status and { 1, 0.45, 0.45 } or (active and { 1, 1, 1 } or { 0.5, 0.5, 0.5 })
			row.label:SetTextColor(color[1], color[2], color[3])
			if e.kind == TYPE_BOOL then
				row.check:SetChecked((e.value or 0) ~= 0)
				if active then row.check:Enable() else row.check:Disable() end
			elseif e.kind == TYPE_LIST then
				UIDropDownMenu_SetText(row.menu, e.choices[(e.value or 0) + 1] or "")
				if active then UIDropDownMenu_EnableDropDown(row.menu) else UIDropDownMenu_DisableDropDown(row.menu) end
			else
				row.slider:SetMinMaxValues(e.min, e.max)
				row.slider:SetValueStep((e.step and e.step > 0) and e.step or 1)
				row.slider:SetValue(e.value or e.min)
				row.value:SetText(valueText(e, e.value or e.min))
				if active then row.slider:Enable() else row.slider:Disable() end
			end
		end
	end
	updating = false
end

-- Reads everything again (rebuilding the rows if the list changed); writes nothing.
function readAll(clientToo)
	local list, imageThere = collect()
	qualitySliderFor(imageThere)
	local shape = {}
	for _, e in ipairs(list) do shape[#shape + 1] = (e.ext or "client") .. "." .. e.key end
	shape = table.concat(shape, ";")
	R.entries, R.byKey = list, {}
	for _, e in ipairs(list) do R.byKey[(e.ext or "client") .. "." .. e.key] = e end
	if shape ~= R.shape then
		R.shape = shape
		layout()
	else
		for _, row in ipairs(R.rows) do
			if row.entry and row.entry.kind then
				row.entry = R.byKey[(row.entry.ext or "client") .. "." .. row.entry.key] or row.entry
			end
		end
	end
	R.paint()
	-- a DERIVED setting changed client CVars: the Effects tab shows them again
	if clientToo and VideoOptionsEffectsPanel and VideoOptionsEffectsPanel.refresh then
		VideoOptionsEffectsPanel.refresh(VideoOptionsEffectsPanel)
	end
end
R.readAll = readAll

-- ------------------------------------------------------------ Opening, OK, Cancel, Default

-- Every CVar behind a Video control, and ours: what Cancel puts back after a DERIVED change.
local function videoCVars()
	local t = { maxFPS = GetCVar("maxFPS"), maxFPSBk = GetCVar("maxFPSBk") }
	for _, p in ipairs(VideoOptionsFrame.categoryList or {}) do
		for _, c in ipairs(p.controls or {}) do
			if c.cvar then t[c.cvar] = GetCVar(c.cvar) end
		end
	end
	return t
end

local function takeSnapshot()
	R.dirty, R.derivedChanged = {}, false
	readAll(false)
	R.opened = {}
	for _, e in ipairs(R.entries) do R.opened[(e.ext or "client") .. "." .. e.key] = e.value end
	R.openedCVars = videoCVars()
end
R.takeSnapshot = takeSnapshot
R.dirty = {}

VideoOptionsFrame:HookScript("OnShow", takeSnapshot)

panel.okay = function()
	for ext in pairs(R.dirty or {}) do ForeverUI_SaveSettings(ext) end
	-- Apply keeps the window open: what is kept now is the new starting point
	R.dirty, R.derivedChanged = {}, false
	R.opened = {}
	for _, e in ipairs(R.entries) do R.opened[(e.ext or "client") .. "." .. e.key] = current(e) end
	R.openedCVars = videoCVars()
end

panel.cancel = function()
	local touched = {}
	for _, e in ipairs(R.entries) do
		local was = R.opened and R.opened[(e.ext or "client") .. "." .. e.key]
		if was ~= nil and not e.derived and current(e) ~= was then
			if e.cvar then SetCVar(e.cvar, was) else ForeverUI_SetSetting(e.ext, e.key, was); touched[e.ext] = true end
		end
	end
	if R.derivedChanged and R.openedCVars then
		for cvar, was in pairs(R.openedCVars) do
			if GetCVar(cvar) ~= was then SetCVar(cvar, was) end
		end
	end
	for ext in pairs(R.dirty or {}) do touched[ext] = true end
	for ext in pairs(touched) do ForeverUI_SaveSettings(ext) end
	R.dirty, R.derivedChanged = {}, false
end

panel.default = function()
	for _, e in ipairs(R.entries) do
		if not e.derived and e.def ~= nil and current(e) ~= e.def then
			if e.cvar then SetCVar(e.cvar, e.def) else ForeverUI_SetSetting(e.ext, e.key, e.def); R.dirty[e.ext] = true end
		end
	end
	readAll(false)
end

panel.refresh = function()
	readAll(false)
end

-- sizes are known once the tab shows: count the rows that fit again
panel:SetScript("OnShow", function()
	R.shape = nil
	readAll(false)
end)
-- another tab, or the window closing: an open list closes
panel:SetScript("OnHide", function()
	if CloseDropDownMenus then CloseDropDownMenus() end
end)

-- an open tab follows F9 (Revision changes)
panel.elapsed = 0
panel:SetScript("OnUpdate", function(self, elapsed)
	self.elapsed = self.elapsed + (elapsed or 0)
	if self.elapsed < N.watch then return end
	self.elapsed = 0
	if not _G.ForeverUI_SettingsInfo then return end
	local changed = false
	R.revisions = R.revisions or {}
	for _, ext in ipairs(R.exts) do
		local t, _, revision = ForeverUI_SettingsInfo(ext)
		local was = R.revisions[ext]
		R.revisions[ext] = t and revision or false
		if was ~= nil and was ~= R.revisions[ext] then changed = true end
	end
	if changed then readAll(true) end
end)

if OptionsFrame_AddCategory then
	OptionsFrame_AddCategory(VideoOptionsFrame, panel)
elseif VideoOptionsFrame.categoryList then
	table.insert(VideoOptionsFrame.categoryList, panel)
end

-- before the first opening too: OK on another tab must not write the Quality slider
qualitySliderFor(_G.ForeverUI_SettingsInfo ~= nil and ForeverUI_SettingsInfo("image") ~= nil)
