#ifndef GAME_MAP_TILE_DRAW_INDEX_H
#define GAME_MAP_TILE_DRAW_INDEX_H

#include <cstddef>
#include <cstdint>
#include <vector>

struct STileLayerDrawInfo;

// Tiles are uploaded in row-major order, omitting empty cells. Keep the
// first tile of each row and the number of drawn tiles before each cell.
class CTileDrawIndex
{
private:
	size_t m_Stride = 0;
	std::vector<uint32_t> m_vRowStarts;
	std::vector<uint8_t> m_vOffsets8;
	std::vector<uint16_t> m_vOffsets16;

public:
	void Init(size_t Width, size_t Height);
	void MarkDraw(size_t x, size_t y);
	void Finish();
	void AppendDraws(size_t X0, size_t X1, size_t Y0, size_t Y1, std::vector<STileLayerDrawInfo> &vDraws) const;
};

#endif
