#pragma once
#include <array>

#include <stdint.h>
#include <string>

class Square
{
public:
	Square() = default;
	Square(uint8_t ind);
	Square(uint8_t x, uint8_t y);
	Square(const char* algebraic);
	Square(const std::string& algebraic);

	bool inBounds() const;
	bool outOfBounds() const;
	bool operator==(const Square& other) const;
	bool operator<(const Square& other) const;
	
	operator uint8_t() const;

	std::string toAlgebraic() const;

	//returns all squares that are in-bounds of conventional 8x8 chessboard (mostly used to make iterating easier)
	static constexpr std::array<Square, 64> all_inBounds()
	{
		return []() {
			std::array<Square, 64> ret;
			for (int y = 0; y < 8; ++y)
				for (int x = 0; x < 8; ++x)
					ret[y * 8 + x] = Square(x, y);
			return ret;
			}();
	}
private:
	uint8_t index;
};