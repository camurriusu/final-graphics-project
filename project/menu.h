#ifndef MENU_H
#define MENU_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <limits>
#include <string>
#include <vector>

enum SettingType { SWITCH, NUMBER };

// What has to be made again after a change, TERRAIN includes the models standing on it
enum Remake { NOTHING, MODELS, TERRAIN };

// Limit for numbers that can be anything
constexpr float ANY = std::numeric_limits<float>::max();

// One line of the menu. Numbers have a slider for useful values, and a box to type any other
struct Setting {
	const char *name;
	float *value;
	SettingType type;
	float sliderStart;
	float sliderEnd;
	float step;
	float lowest;
	float highest;

	Remake remake;

	float defaultValue;
};

// Opens and closes when clicked
struct Section {
	const char *name;
	bool open;
	std::vector<Setting> settings;
};

// Window on the right of the screen to change graphics settings with mouse and keyboard
struct Menu {
	std::vector<Section> sections;
	bool visible;

	// Set when a value changes, main.cpp turns them off again
	bool changed;
	Remake remake;

	// Lines that can be scrolled to: section and setting number, or -1 for the section's own line
	std::vector<glm::ivec2> rows;
	int selectedRow;
	float scroll;

	// Number being typed, cursor is the number of letters before it
	bool typing;
	std::string typedText;
	int cursor;
	bool allSelected;

	bool draggingSlider;
	bool draggingScrollbar;
	glm::vec2 mouse;

	// Sizes are for a window of 1024 x 768, scale makes them fit the real one
	float scale;
	glm::vec2 screenSize;

	// Position, texture coordinate and colour of each corner, only remade after something changed
	bool outdated;
	std::vector<float> vertices;
	GLsizei frameCorners;
	GLsizei rowCorners;
	float shownFps;
	GLuint vertexArrayID;
	GLuint vertexBufferID;

	GLuint fontTextureID;
	float letterWidths[96];

	GLuint programID;

	void initialize();
	void toggle();

	// Input
	void keyPressed(int key);
	bool editText(int key);
	void letterTyped(unsigned int letter);
	void mousePressed();
	void mouseReleased();
	void mouseMoved(const glm::vec2 &pixel);
	void mouseScrolled(float amount);

	// Changing values
	Setting *selectedSetting();
	void setValue(Setting &setting, float value);
	void dragSlider();
	void startTyping();
	void finishTyping();
	void cancelTyping();
	void clearText();

	// Layout
	void updateRows();
	void moveScroll(float newScroll);
	float maxScroll() const;
	float panelLeft() const;
	bool isMouseOver() const;
	float rowsBottom() const;

	// Drawing
	void addCorners(glm::vec2 position, glm::vec2 size, glm::vec2 uv, glm::vec2 uvSize, const glm::vec4 &color);
	void addBox(glm::vec2 position, glm::vec2 size, const glm::vec4 &color);
	void addText(const std::string &text, glm::vec2 position, const glm::vec4 &color);
	float textWidth(const std::string &text) const;
	void addFrame();
	void addRow(int row, float y);
	void render(int screenWidth, int screenHeight, float fps);
	void cleanup() const;
};

#endif //MENU_H
