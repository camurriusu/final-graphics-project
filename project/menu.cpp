#include "menu.h"
#include "settings.h"
#include <render/shader.h>
#include <render/texture.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>

// Font image has 16 x 6 letters from space onwards, the last one has a white box in the middle
static constexpr int FONT_COLUMNS = 16;
static constexpr int FONT_ROWS = 6;
static constexpr int LETTER_WIDTH = 32;
static constexpr int LETTER_HEIGHT = 40;
static const TextureFile FONT_FILE = {"fontTexture", "../project/textures/font.png", GL_RGB};

// Layout, positions inside the panel are measured from its left side
static constexpr float PANEL_WIDTH = 400.0f;
static constexpr float MARGIN = 14.0f;
static constexpr float ROWS_TOP = MARGIN + 40.0f;
static constexpr float HELP_HEIGHT = 50.0f;
static constexpr float ROW_HEIGHT = 25.0f;
static constexpr float TEXT_SIZE = 18.0f;
static constexpr float NAME_LEFT = 14.0f;
static constexpr float SLIDER_LEFT = 190.0f;
static constexpr float SLIDER_WIDTH = 105.0f;
static constexpr float BOX_LEFT = 308.0f;
static constexpr float BOX_WIDTH = 72.0f;
static constexpr float SCROLLBAR_LEFT = 388.0f;
static constexpr float SCROLLBAR_WIDTH = 6.0f;

static const glm::vec4 BACKGROUND(0.02f, 0.06f, 0.1f, 0.85f);
static const glm::vec4 ICE_BLUE(0.55f, 0.85f, 1.0f, 1.0f);
static const glm::vec4 YELLOW(1.0f, 0.78f, 0.2f, 1.0f);
static const glm::vec4 WHITE(1.0f, 1.0f, 1.0f, 1.0f);
static const glm::vec4 GREY(0.75f, 0.8f, 0.85f, 1.0f);
static const glm::vec4 FAINT(1.0f, 1.0f, 1.0f, 0.12f);
static const glm::vec4 HIGHLIGHT(0.25f, 0.55f, 0.75f, 1.0f);

static std::string numberText(const float value) {
	std::stringstream stream;
	stream << std::setprecision(5) << value;
	return stream.str();
}

void Menu::initialize() {
	// Name, value, type, start and end of the slider, step, lowest and highest that can be typed,
	// what has to be made again. Lowest is just above 0 where a value is divided by
	sections = {
		{"Camera", false, {
			{"Field of view (deg)", &settings.fieldOfView, NUMBER, 20, 120, 1, 5, 170},
			{"Camera distance", &settings.cameraDistance, NUMBER, 5, 50, 1, 0.1f, 1000},
			{"Exposure", &settings.exposure, NUMBER, 0, 3, 0.1f, 0, ANY},
			{"Gamma", &settings.gamma, NUMBER, 1, 4, 0.1f, 0.1f, ANY}}},
		{"Lighting", false, {
			{"Sun elevation (deg)", &settings.sunHeight, NUMBER, 1, 89, 1, 1, 89},
			{"Sun azimuth (deg)", &settings.sunSide, NUMBER, 0, 360, 5, 0, 360},
			{"Sun intensity (red)", &settings.sunColor.r, NUMBER, 0, 10, 0.1f, 0, ANY},
			{"Sun intensity (green)", &settings.sunColor.g, NUMBER, 0, 10, 0.1f, 0, ANY},
			{"Sun intensity (blue)", &settings.sunColor.b, NUMBER, 0, 10, 0.1f, 0, ANY},
			{"Ambient light (red)", &settings.skyLight.r, NUMBER, 0, 1, 0.05f, 0, ANY},
			{"Ambient light (green)", &settings.skyLight.g, NUMBER, 0, 1, 0.05f, 0, ANY},
			{"Ambient light (blue)", &settings.skyLight.b, NUMBER, 0, 1, 0.05f, 0, ANY},
			{"Flame intensity", &settings.flameBrightness, NUMBER, 0, 20, 0.5f, 0, ANY},
			{"Boost flame intensity", &settings.boostFlameBrightness, NUMBER, 0, 20, 0.5f, 0, ANY}}},
		{"Specular highlights", false, {
			{"Model intensity", &settings.specularIntensity, NUMBER, 0, 5, 0.1f, 0, ANY},
			{"Ice intensity", &settings.iceSpecularIntensity, NUMBER, 0, 5, 0.1f, 0, ANY},
			{"Schlick Fresnel term", &settings.schlickFresnel, SWITCH, 0, 1, 1, 0, 1},
			{"Smith geometry term", &settings.smithGeometry, SWITCH, 0, 1, 1, 0, 1}}},
		{"Fog", false, {
			{"Start distance", &settings.viewDistance, NUMBER, 0, 1500, 50, 0, 3000},
			{"Transition length", &settings.fogLength, NUMBER, 50, 500, 50, 1, 1000},
			{"Sky sample height", &settings.fogColorHeight, NUMBER, 0, 0.5f, 0.01f, 0, ANY}}},
		{"Shadows", false, {
			{"Enabled", &settings.shadows, SWITCH, 0, 1, 1, 0, 1},
			{"Near map resolution", &settings.nearShadowSize, NUMBER, 256, 8192, 256, 256, 8192},
			{"Far map resolution", &settings.farShadowSize, NUMBER, 256, 8192, 256, 256, 8192},
			{"Drone map resolution", &settings.droneShadowSize, NUMBER, 64, 2048, 64, 64, 4096},
			{"Near map half-width", &settings.nearShadowRange, NUMBER, 10, 500, 10, 1, ANY},
			{"Drone map half-width", &settings.droneShadowRange, NUMBER, 5, 30, 1, 1, ANY},
			{"Near/drone depth bias", &settings.nearShadowBias, NUMBER, 0, 0.001f, 0.00001f, -ANY, ANY},
			{"Far depth bias", &settings.farShadowBias, NUMBER, 0, 0.001f, 0.00001f, -ANY, ANY},
			{"Max slope bias scale", &settings.maxBiasScale, NUMBER, 1, 50, 1, 1, ANY},
			{"Filter width (texels)", &settings.shadowBlur, NUMBER, 0, 3, 0.1f, 0, ANY},
			{"Update distance", &settings.shadowRedrawDistance, NUMBER, 0, 100, 5, 0, ANY}}},
		{"Ambient occlusion", false, {
			{"Enabled", &settings.ssao, SWITCH, 0, 1, 1, 0, 1},
			{"Intensity", &settings.ssaoStrength, NUMBER, 0, 10, 0.5f, 0, ANY},
			{"Sample radius", &settings.ssaoRadius, NUMBER, 0.5f, 15, 0.5f, 0.01f, ANY},
			{"Depth bias", &settings.ssaoBias, NUMBER, 0, 0.5f, 0.01f, -ANY, ANY},
			{"Bias per unit depth", &settings.ssaoBiasPerUnit, NUMBER, 0, 0.02f, 0.001f, -ANY, ANY},
			{"Fade start distance", &settings.ssaoFadeStart, NUMBER, 0, 500, 10, 0, ANY},
			{"Fade end distance", &settings.ssaoFadeEnd, NUMBER, 0, 500, 10, 0, ANY}}},
		{"Bloom", false, {
			{"Enabled", &settings.bloom, SWITCH, 0, 1, 1, 0, 1},
			{"Intensity", &settings.bloomStrength, NUMBER, 0, 5, 0.1f, 0, ANY},
			{"Brightness threshold", &settings.bloomThreshold, NUMBER, 0, 10, 0.1f, 0, ANY},
			{"Blur iterations", &settings.bloomPasses, NUMBER, 0, 10, 1, 0, 30}}},
		{"Ray tracing", false, {
			{"Ice mirror reflections", &settings.tracedReflections, SWITCH, 0, 1, 1, 0, 1},
			{"Soft shadows", &settings.tracedShadows, SWITCH, 0, 1, 1, 0, 1},
			{"Sun radius (deg)", &settings.sunRadius, NUMBER, 0, 5, 0.1f, 0, 45},
			{"Shadow rays per pixel", &settings.shadowRays, NUMBER, 1, 8, 1, 1, 64}}},
		{"Terrain generation", false, {
			{"Base noise scale", &settings.hillWidth, NUMBER, 100, 1000, 10, 1, ANY, TERRAIN},
			{"Max hill height", &settings.hillHeight, NUMBER, 0, 400, 10, -ANY, ANY, TERRAIN},
			{"Noise octaves", &settings.octaves, NUMBER, 1, 8, 1, 1, 10, TERRAIN},
			{"Octave persistence", &settings.octaveStrength, NUMBER, 0, 0.7f, 0.05f, 0, 1, TERRAIN},
			{"Octave lacunarity", &settings.octaveScale, NUMBER, 1, 3, 0.1f, 0, ANY, TERRAIN},
			{"Height exponent", &settings.valleyFlatness, NUMBER, 0.5f, 5, 0.1f, 0, ANY, TERRAIN},
			{"Ice level", &settings.iceHeight, NUMBER, 0, 60, 1, -ANY, ANY, MODELS},
			{"Chunk updates/frame", &settings.chunkRemakes, NUMBER, 1, 32, 1, 1, 10000}}},
		{"Terrain materials", false, {
			{"Rock slope threshold", &settings.rockSteepness, NUMBER, 0, 0.5f, 0.01f, 0, 1},
			{"Rock blend width", &settings.rockEdgeWidth, NUMBER, 0, 0.3f, 0.01f, 0.0001f, ANY},
			{"Rock blend roughness", &settings.rockEdgeRoughness, NUMBER, 0, 1, 0.05f, -ANY, ANY},
			{"Texture tile size", &settings.terrainTileSize, NUMBER, 1, 30, 1, 0.01f, ANY},
			{"Normal map strength", &settings.terrainBumps, NUMBER, 0, 20, 0.5f, -ANY, ANY},
			{"Rock brightness", &settings.rockBrightness, NUMBER, 0, 4, 0.1f, 0, ANY},
			{"Snow brightness", &settings.snowBrightness, NUMBER, 0, 4, 0.1f, 0, ANY},
			{"Gravel brightness", &settings.gravelBrightness, NUMBER, 0, 4, 0.1f, 0, ANY},
			{"Rock variation scale", &settings.rockPatchSize, NUMBER, 5, 200, 5, 0.01f, ANY},
			{"Snow variation scale", &settings.snowPatchSize, NUMBER, 5, 200, 5, 0.01f, ANY},
			{"Gravel shore height", &settings.shoreHeight, NUMBER, -3, 10, 0.5f, -ANY, ANY}}},
		{"Boulders", false, {
			{"Max groups per chunk", &settings.boulderGroups, NUMBER, 0, 10, 1, 0, 50, MODELS},
			{"Max group size", &settings.boulderGroupSize, NUMBER, 1, 10, 1, 0, 50, MODELS},
			{"Group radius", &settings.boulderGroupRadius, NUMBER, 0, 50, 5, 0, ANY, MODELS},
			{"Min length", &settings.boulderMinLength, NUMBER, 1, 50, 1, 0.1f, ANY, MODELS},
			{"Max length", &settings.boulderMaxLength, NUMBER, 1, 50, 1, 0.1f, ANY, MODELS},
			{"Max ground slope", &settings.boulderMaxSlope, NUMBER, 0, 1, 0.05f, 0, ANY, MODELS},
			{"Brightness", &settings.boulderBrightness, NUMBER, 0, 1, 0.05f, 0, ANY},
			{"Normal map strength", &settings.boulderBumps, NUMBER, 0, 5, 0.1f, -ANY, ANY}}},
		{"Watchtowers", false, {
			{"Height", &settings.towerHeight, NUMBER, 10, 200, 5, 0.1f, ANY, MODELS},
			{"Mean spacing", &settings.towerDistance, NUMBER, 200, 1500, 50, 100, ANY, MODELS},
			{"Max ground slope", &settings.towerMaxSlope, NUMBER, 0, 0.5f, 0.01f, 0, ANY, MODELS},
			{"Max tilt (deg)", &settings.towerMaxTilt, NUMBER, 0, 15, 0.5f, 0, 30, MODELS},
			{"Footprint radius ratio", &settings.towerBaseRadius, NUMBER, 0, 1, 0.05f, 0, ANY, MODELS},
			{"Placement attempts", &settings.towerTries, NUMBER, 0, 200, 5, 0, 1000, MODELS},
			{"Placement area ratio", &settings.towerSquarePart, NUMBER, 0.1f, 1, 0.05f, 0, 1, MODELS}}},
		{"X-wing", false, {
			// Has to be faster than the boosting drone to reach it
			{"Speed", &settings.xwingSpeed, NUMBER, 250, 600, 10, 0, 10000},
			{"Length", &settings.xwingLength, NUMBER, 5, 100, 5, 0.1f, ANY},
			{"Min flight delay (s)", &settings.xwingMinWait, NUMBER, 0, 300, 5, 0, ANY},
			{"Max flight delay (s)", &settings.xwingMaxWait, NUMBER, 0, 300, 5, 0, ANY},
			{"Forward offset", &settings.xwingAhead, NUMBER, 0, 600, 25, 0, ANY},
			{"Hill clearance", &settings.xwingHillClearance, NUMBER, 10, 150, 5, -ANY, ANY}}},
		{"Ice", false, {
			{"Texture tile size", &settings.iceTileSize, NUMBER, 1, 100, 1, 0.01f, ANY},
			{"Ice brightness", &settings.iceBrightness, NUMBER, 0, 2, 0.05f, 0, ANY},
			{"Frost brightness", &settings.frostBrightness, NUMBER, 0, 2, 0.05f, 0, ANY},
			{"Frost variation scale", &settings.frostPatchSize, NUMBER, 5, 200, 5, 0.01f, ANY},
			{"Ice normal strength", &settings.iceBumps, NUMBER, 0, 0.3f, 0.01f, -ANY, ANY},
			{"Frost normal strength", &settings.frostBumps, NUMBER, 0, 10, 0.1f, -ANY, ANY},
			{"Mirror/highlight F0", &settings.iceReflection, NUMBER, 0, 1, 0.05f, 0, 1}}},
	};

	// Settings keep the value they start with as their default
	for (Section &section : sections) {
		for (Setting &setting : section.settings)
			setting.defaultValue = *setting.value;
	}
	updateRows();

	programID = LoadShadersFromFile("../project/shader/menu.vert", "../project/shader/menu.frag");
	if (programID == 0) std::cerr << "Failed to load menu shaders." << std::endl;
	LoadTextures(programID, &FONT_FILE, 1, &fontTextureID);

	// Width of each letter, from its last column with a lit pixel
	constexpr int imageWidth = FONT_COLUMNS * LETTER_WIDTH;
	std::vector<unsigned char> pixels(imageWidth * FONT_ROWS * LETTER_HEIGHT);
	glBindTexture(GL_TEXTURE_2D, fontTextureID);
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RED, GL_UNSIGNED_BYTE, pixels.data());
	for (int i = 0; i < 96; ++i) {
		int width = 6;		// Space
		for (int y = 0; y < LETTER_HEIGHT; ++y) {
			for (int x = 0; x < LETTER_WIDTH; ++x) {
				const int row = i / FONT_COLUMNS * LETTER_HEIGHT + y;
				const int column = i % FONT_COLUMNS * LETTER_WIDTH + x;
				if (pixels[row * imageWidth + column] > 100)
					width = std::max(width, x);
			}
		}
		letterWidths[i] = (width + 3.0f) * TEXT_SIZE / LETTER_HEIGHT;
	}

	glGenVertexArrays(1, &vertexArrayID);
	glBindVertexArray(vertexArrayID);
	glGenBuffers(1, &vertexBufferID);
	glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
	constexpr GLsizei stride = 8 * sizeof(float);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)(2 * sizeof(float)));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, (void*)(4 * sizeof(float)));
	glBindVertexArray(0);
}

void Menu::toggle() {
	finishTyping();
	mouseReleased();
	visible = !visible;
	outdated = true;
}

// ---- Input ----

void Menu::keyPressed(const int key) {
	if (!visible)
		return;
	outdated = true;

	// Move through the rows, starting again at the other end
	if (key == GLFW_KEY_DOWN || key == GLFW_KEY_UP) {
		finishTyping();
		const int count = int(rows.size());
		selectedRow = (selectedRow + (key == GLFW_KEY_DOWN ? 1 : count - 1)) % count;

		// Scroll until the row is in view
		const float top = selectedRow * ROW_HEIGHT;
		moveScroll(glm::clamp(scroll, top + ROW_HEIGHT - (rowsBottom() - ROWS_TOP), top));
		return;
	}

	if (typing && editText(key))
		return;

	Setting *setting = selectedSetting();
	const bool enter = key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER;

	if (!setting) {
		if (enter || key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT) {
			Section &section = sections[rows[selectedRow].x];
			section.open = !section.open;
			updateRows();
		}
	} else if (enter) {
		if (setting->type == SWITCH)
			setValue(*setting, 1.0f - *setting->value);
		else if (typing)
			finishTyping();
		else
			startTyping();
	} else if (key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT) {
		const float value = *setting->value + (key == GLFW_KEY_RIGHT ? setting->step : -setting->step);

		// Round to a small part of a step, so tiny errors don't add up
		const float part = setting->step / 100.0f;
		setValue(*setting, std::round(value / part) * part);
	} else if (key == GLFW_KEY_R) {
		cancelTyping();
		setValue(*setting, setting->defaultValue);
	}
}

// Keys that work differently inside a box, false for all others
bool Menu::editText(const int key) {
	const int length = int(typedText.size());
	if (key == GLFW_KEY_LEFT)
		cursor = allSelected ? 0 : std::max(cursor - 1, 0);
	else if (key == GLFW_KEY_RIGHT)
		cursor = allSelected ? length : std::min(cursor + 1, length);
	else if ((key == GLFW_KEY_BACKSPACE || key == GLFW_KEY_DELETE) && allSelected)
		clearText();
	else if (key == GLFW_KEY_BACKSPACE && cursor > 0)
		typedText.erase(--cursor, 1);
	else if (key == GLFW_KEY_DELETE && cursor < length)
		typedText.erase(cursor, 1);
	else
		return false;
	allSelected = false;
	return true;
}

// Numbers go into the box of the selected setting
void Menu::letterTyped(const unsigned int letter) {
	const Setting *setting = selectedSetting();
	if (!visible || !setting || setting->type == SWITCH)
		return;

	if ((letter >= '0' && letter <= '9') || letter == '.' || letter == '-') {
		if (!typing)
			startTyping();

		// Typing replaces selected text
		if (allSelected)
			clearText();
		if (typedText.size() < 9)
			typedText.insert(cursor++, 1, char(letter));
		outdated = true;
	}
}

void Menu::mousePressed() {
	if (!visible)
		return;
	outdated = true;

	const float x = mouse.x - panelLeft();
	const int row = int((mouse.y - ROWS_TOP + scroll) / ROW_HEIGHT);
	const bool onRows = isMouseOver() && mouse.y >= ROWS_TOP && mouse.y < rowsBottom();

	// Clicking again in the same box moves the cursor there
	if (typing && onRows && row == selectedRow && x >= BOX_LEFT && x < SCROLLBAR_LEFT) {
		allSelected = false;
		cursor = 0;
		float letterLeft = BOX_LEFT + BOX_WIDTH - 5.0f - textWidth(typedText);
		for (const char letter : typedText) {
			const float width = letterWidths[letter - ' '];
			if (x > letterLeft + width / 2.0f)
				++cursor;
			letterLeft += width;
		}
		return;
	}

	finishTyping();
	if (!onRows)
		return;

	if (x >= SCROLLBAR_LEFT) {
		draggingScrollbar = true;
		return;
	}
	if (row >= int(rows.size()))
		return;
	selectedRow = row;

	Setting *setting = selectedSetting();
	if (!setting) {
		Section &section = sections[rows[row].x];
		section.open = !section.open;
		updateRows();
	} else if (setting->type == SWITCH) {
		if (x >= BOX_LEFT)
			setValue(*setting, 1.0f - *setting->value);
	} else if (x >= BOX_LEFT) {
		startTyping();
	} else if (x >= SLIDER_LEFT - 5.0f && x <= SLIDER_LEFT + SLIDER_WIDTH + 5.0f) {
		draggingSlider = true;
		dragSlider();
	}
}

void Menu::mouseReleased() {
	// Making the terrain is slow, so wait until the slider is let go
	if (draggingSlider)
		remake = std::max(remake, selectedSetting()->remake);
	draggingSlider = false;
	draggingScrollbar = false;
}

void Menu::mouseMoved(const glm::vec2 &pixel) {
	const float moved = pixel.y / scale - mouse.y;
	mouse = pixel / scale;

	if (draggingSlider)
		dragSlider();
	if (draggingScrollbar)
		moveScroll(scroll + moved * rows.size() * ROW_HEIGHT / (rowsBottom() - ROWS_TOP));
}

void Menu::mouseScrolled(const float amount) {
	if (isMouseOver())
		moveScroll(scroll - amount * 2.0f * ROW_HEIGHT);
}

// ---- Changing values ----

// Null when the section's own line is selected
Setting *Menu::selectedSetting() {
	const glm::ivec2 row = rows[selectedRow];
	return row.y < 0 ? nullptr : &sections[row.x].settings[row.y];
}

void Menu::setValue(Setting &setting, const float value) {
	*setting.value = glm::clamp(value, setting.lowest, setting.highest);
	changed = true;
	if (!draggingSlider)
		remake = std::max(remake, setting.remake);
	outdated = true;
}

// Value from the mouse position, in whole steps inside the range of the slider
void Menu::dragSlider() {
	Setting &setting = *selectedSetting();
	const float amount = glm::clamp((mouse.x - panelLeft() - SLIDER_LEFT) / SLIDER_WIDTH, 0.0f, 1.0f);
	const float value = setting.sliderStart + amount * (setting.sliderEnd - setting.sliderStart);
	const float rounded = std::round(value / setting.step) * setting.step;
	setValue(setting, glm::clamp(rounded, setting.sliderStart, setting.sliderEnd));
}

// Put the current number in the box, all selected
void Menu::startTyping() {
	typing = true;
	typedText = numberText(*selectedSetting()->value);
	cursor = int(typedText.size());
	allSelected = true;
	outdated = true;
}

// Use the typed number, or keep the old value if it isn't one or nothing was typed
void Menu::finishTyping() {
	if (typing && typedText != numberText(*selectedSetting()->value)) {
		std::stringstream stream(typedText);
		float value;
		if (stream >> value)
			setValue(*selectedSetting(), value);
	}
	cancelTyping();
}

void Menu::cancelTyping() {
	typing = false;
	clearText();
	outdated = true;
}

void Menu::clearText() {
	typedText.clear();
	cursor = 0;
	allSelected = false;
}

// ---- Layout ----

// List the lines of all sections, with settings only for open ones
void Menu::updateRows() {
	rows.clear();
	for (int i = 0; i < int(sections.size()); ++i) {
		rows.push_back(glm::ivec2(i, -1));
		for (int j = 0; sections[i].open && j < int(sections[i].settings.size()); ++j)
			rows.push_back(glm::ivec2(i, j));
	}
	moveScroll(scroll);
}

void Menu::moveScroll(const float newScroll) {
	scroll = glm::clamp(newScroll, 0.0f, maxScroll());
	outdated = true;
}

float Menu::maxScroll() const {
	return std::max(rows.size() * ROW_HEIGHT - (rowsBottom() - ROWS_TOP), 0.0f);
}

float Menu::panelLeft() const {
	return screenSize.x - PANEL_WIDTH - MARGIN;
}

bool Menu::isMouseOver() const {
	return visible && mouse.x >= panelLeft() && mouse.x < panelLeft() + PANEL_WIDTH
		&& mouse.y >= MARGIN && mouse.y < screenSize.y - MARGIN;
}

float Menu::rowsBottom() const {
	return screenSize.y - MARGIN - HELP_HEIGHT;
}

// ---- Drawing ----

// Two triangles
void Menu::addCorners(const glm::vec2 position, const glm::vec2 size, const glm::vec2 uv, const glm::vec2 uvSize, const glm::vec4 &color) {
	constexpr int corners[6][2] = {{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}};
	for (const auto &corner : corners) {
		const glm::vec2 c(corner[0], corner[1]);
		const glm::vec2 p = position + c * size;
		const glm::vec2 t = uv + c * uvSize;
		vertices.insert(vertices.end(), {p.x, p.y, t.x, t.y, color.r, color.g, color.b, color.a});
	}
}

void Menu::addBox(const glm::vec2 position, const glm::vec2 size, const glm::vec4 &color) {
	// Middle of the white letter
	const glm::vec2 white((FONT_COLUMNS - 0.5f) / FONT_COLUMNS, (FONT_ROWS - 0.5f) / FONT_ROWS);
	addCorners(position, size, white, glm::vec2(0.0f), color);
}

void Menu::addText(const std::string &text, glm::vec2 position, const glm::vec4 &color) {
	const glm::vec2 size = glm::vec2(LETTER_WIDTH, LETTER_HEIGHT) * (TEXT_SIZE / LETTER_HEIGHT);
	const glm::vec2 uvSize(1.0f / FONT_COLUMNS, 1.0f / FONT_ROWS);
	for (const char letter : text) {
		const int i = letter - ' ';
		addCorners(position, size, glm::vec2(i % FONT_COLUMNS, i / FONT_COLUMNS) * uvSize, uvSize, color);
		position.x += letterWidths[i];
	}
}

float Menu::textWidth(const std::string &text) const {
	float width = 0.0f;
	for (const char letter : text)
		width += letterWidths[letter - ' '];
	return width;
}

// Background, title, scrollbar and help
void Menu::addFrame() {
	const float left = panelLeft();
	const float bottom = screenSize.y - MARGIN;
	addBox(glm::vec2(left, MARGIN), glm::vec2(PANEL_WIDTH, bottom - MARGIN), BACKGROUND);
	addBox(glm::vec2(left, MARGIN), glm::vec2(3.0f, bottom - MARGIN), ICE_BLUE);

	std::stringstream stream;
	stream << std::fixed << std::setprecision(0) << shownFps << " FPS";
	addText("GRAPHICS SETTINGS", glm::vec2(left + NAME_LEFT, MARGIN + 10.0f), WHITE);
	addText(stream.str(), glm::vec2(left + BOX_LEFT + BOX_WIDTH - textWidth(stream.str()), MARGIN + 10.0f), YELLOW);

	addText("Drag outside the panel to rotate the camera", glm::vec2(left + NAME_LEFT, bottom - 44.0f), GREY);
	addText("Enter: confirm     R: reset value     Tab: close", glm::vec2(left + NAME_LEFT, bottom - 23.0f), GREY);

	// Scrollbar shows which part of all rows is in view
	if (maxScroll() > 0.0f) {
		const float height = rowsBottom() - ROWS_TOP;
		const float total = rows.size() * ROW_HEIGHT;
		addBox(glm::vec2(left + SCROLLBAR_LEFT, ROWS_TOP), glm::vec2(SCROLLBAR_WIDTH, height), FAINT);
		addBox(glm::vec2(left + SCROLLBAR_LEFT, ROWS_TOP + height * scroll / total), glm::vec2(SCROLLBAR_WIDTH, height * height / total), ICE_BLUE);
	}
}

void Menu::addRow(const int row, const float y) {
	const float left = panelLeft();
	const Section &section = sections[rows[row].x];
	const bool selected = row == selectedRow;
	const float textY = y + 3.0f;
	if (selected)
		addBox(glm::vec2(left + 3.0f, y), glm::vec2(SCROLLBAR_LEFT - 8.0f, ROW_HEIGHT), FAINT);

	if (rows[row].y < 0) {
		addText(section.name, glm::vec2(left + NAME_LEFT, textY), selected ? YELLOW : ICE_BLUE);
		addText(section.open ? "-" : "+", glm::vec2(left + BOX_LEFT + BOX_WIDTH - 12.0f, textY), ICE_BLUE);
		addBox(glm::vec2(left + NAME_LEFT, y + ROW_HEIGHT - 1.0f), glm::vec2(BOX_LEFT + BOX_WIDTH - NAME_LEFT, 1.0f), FAINT);
		return;
	}

	const Setting &setting = section.settings[rows[row].y];
	const float value = *setting.value;
	addText(setting.name, glm::vec2(left + NAME_LEFT + 10.0f, textY), selected ? WHITE : GREY);

	if (setting.type == SWITCH) {
		// Square on the right when on
		const bool on = value == 1.0f;
		addBox(glm::vec2(left + BOX_LEFT + BOX_WIDTH - 36.0f, y + 5.0f), glm::vec2(36.0f, 15.0f), on ? ICE_BLUE : FAINT);
		addBox(glm::vec2(left + BOX_LEFT + BOX_WIDTH - (on ? 17.0f : 34.0f), y + 7.0f), glm::vec2(15.0f, 11.0f), on ? BACKGROUND : GREY);
		return;
	}

	// Line filled up to the value, with a handle that stops at the end if a typed number is further
	const float amount = glm::clamp((value - setting.sliderStart) / (setting.sliderEnd - setting.sliderStart), 0.0f, 1.0f);
	const float filled = SLIDER_WIDTH * amount;
	addBox(glm::vec2(left + SLIDER_LEFT, y + 12.0f), glm::vec2(SLIDER_WIDTH, 2.0f), FAINT);
	addBox(glm::vec2(left + SLIDER_LEFT, y + 12.0f), glm::vec2(filled, 2.0f), ICE_BLUE);
	addBox(glm::vec2(left + SLIDER_LEFT + filled - 2.0f, y + 6.0f), glm::vec2(4.0f, 14.0f), selected ? YELLOW : WHITE);

	// Number on the right of its box
	const bool typingHere = selected && typing;
	const std::string text = typingHere ? typedText : numberText(value);
	const float textLeft = left + BOX_LEFT + BOX_WIDTH - 5.0f - textWidth(text);
	addBox(glm::vec2(left + BOX_LEFT, y + 2.0f), glm::vec2(BOX_WIDTH, ROW_HEIGHT - 4.0f), FAINT);
	if (typingHere) {
		addBox(glm::vec2(left + BOX_LEFT, y + ROW_HEIGHT - 4.0f), glm::vec2(BOX_WIDTH, 2.0f), YELLOW);
		if (allSelected)
			addBox(glm::vec2(textLeft, y + 4.0f), glm::vec2(textWidth(text), ROW_HEIGHT - 9.0f), HIGHLIGHT);
		else
			addBox(glm::vec2(textLeft + textWidth(text.substr(0, cursor)) - 1.0f, y + 4.0f), glm::vec2(1.0f, ROW_HEIGHT - 9.0f), WHITE);
	}
	addText(text, glm::vec2(textLeft, textY), typingHere ? WHITE : value != setting.defaultValue ? YELLOW : GREY);
}

void Menu::render(const int screenWidth, const int screenHeight, const float fps) {
	// Everything grows with the window
	scale = std::min(screenWidth / 1024.0f, screenHeight / 768.0f);
	const glm::vec2 newSize = glm::vec2(screenWidth, screenHeight) / scale;
	if (newSize != screenSize) {
		screenSize = newSize;
		moveScroll(scroll);
	}
	if (!visible)
		return;

	glBindVertexArray(vertexArrayID);
	if (outdated || fps != shownFps) {
		outdated = false;
		shownFps = fps;

		vertices.clear();
		addFrame();
		frameCorners = GLsizei(vertices.size() / 8);
		for (int i = 0; i < int(rows.size()); ++i) {
			const float y = ROWS_TOP + i * ROW_HEIGHT - scroll;
			if (y > ROWS_TOP - ROW_HEIGHT && y < rowsBottom())
				addRow(i, y);
		}
		rowCorners = GLsizei(vertices.size() / 8) - frameCorners;

		glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
		glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_DYNAMIC_DRAW);
	}

	// Flat on top of the finished image
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glUseProgram(programID);
	glUniform2fv(glGetUniformLocation(programID, "screenSize"), 1, &screenSize[0]);
	BindTextures(&fontTextureID, 1);
	glDrawArrays(GL_TRIANGLES, 0, frameCorners);

	// Cut off rows that are scrolled partly out of the panel, measured from the bottom of the screen
	glEnable(GL_SCISSOR_TEST);
	glScissor(0, int((screenSize.y - rowsBottom()) * scale), screenWidth, int((rowsBottom() - ROWS_TOP) * scale));
	glDrawArrays(GL_TRIANGLES, frameCorners, rowCorners);
	glDisable(GL_SCISSOR_TEST);
	glBindVertexArray(0);

	glDisable(GL_BLEND);
	glEnable(GL_CULL_FACE);
	glEnable(GL_DEPTH_TEST);
}

void Menu::cleanup() const {
	glDeleteBuffers(1, &vertexBufferID);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteTextures(1, &fontTextureID);
	glDeleteProgram(programID);
}
