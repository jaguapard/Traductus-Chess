#include "Square.h"
#include <assert.h>

Square::Square(uint8_t ind)
	:index(ind)
{	
}

Square::Square(uint8_t x, uint8_t y)
	:index(y*8+x)
{}

Square::Square(const char* algebraic)
{
	assert(algebraic[0] >= 'a' && algebraic[0] <= 'h');
	assert(algebraic[1] >= '1' && algebraic[1] <= '8');
	*this = Square(algebraic[0] - 'a', algebraic[1] - '1');
}

Square::Square(const std::string& algebraic)
{
	assert(algebraic.length() == 2);
	*this = Square(algebraic.c_str());
}

bool Square::inBounds() const
{
	return index < 64;
}

bool Square::outOfBounds() const
{
	return !inBounds();
}

bool Square::operator==(const Square& other) const
{
	return index == other.index;
}
bool Square::operator<(const Square& other) const
{
	return index < other.index;
}

Square::operator uint8_t() const
{
	return index;
}

std::string Square::toAlgebraic() const
{
	std::string ret = "xx";
	ret[0] = 'a' + index % 8;
	ret[1] = '1' + index / 8;
	return ret;
}
