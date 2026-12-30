#ifndef GAME_MAP_TILE_DRAW_INDEX_H
#define GAME_MAP_TILE_DRAW_INDEX_H

#include <bit>
#include <cstddef>
#include <cstdint>
#include <vector>

// Tiles are uploaded in row-major order, omitting empty cells. Store one
// offset and a coverage mask per 32 cells instead of an offset per cell.
class CTileDrawIndex
{
private:
	class CBlock
	{
	public:
		uint32_t m_FirstTile;
		uint32_t m_Mask;
	};
	std::vector<CBlock> m_vBlocks;

public:
	void Init(size_t CellCount)
	{
		// CountBefore(CellCount) also needs a block at an exact boundary.
		m_vBlocks.assign(CellCount / 32 + 1, {});
	}

	void MarkDraw(size_t Cell)
	{
		m_vBlocks[Cell / 32].m_Mask |= uint32_t{1} << (Cell % 32);
	}

	void Finish()
	{
		uint32_t Count = 0;
		for(auto &Block : m_vBlocks)
		{
			Block.m_FirstTile = Count;
			Count += std::popcount(Block.m_Mask);
		}
	}

	class CRange
	{
	public:
		uint32_t m_FirstIndex;
		uint32_t m_IndexCount;
	};

	// Half-open range of cells within a row, excluding border geometry.
	CRange IndexRange(size_t Begin, size_t End) const
	{
		const uint32_t First = CountBefore(Begin);
		return {First * 6, (CountBefore(End) - First) * 6};
	}

private:
	uint32_t CountBefore(size_t Cell) const
	{
		const auto &Block = m_vBlocks[Cell / 32];
		if(Block.m_Mask == 0)
			return Block.m_FirstTile;
		const uint32_t Mask = (uint32_t{1} << (Cell % 32)) - 1;
		return Block.m_FirstTile + std::popcount(Block.m_Mask & Mask);
	}
};

#endif
