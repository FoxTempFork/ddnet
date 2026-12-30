#ifndef GAME_MAP_TILE_GRID_H
#define GAME_MAP_TILE_GRID_H

#include <game/mapitems.h>

#include <algorithm>
#include <array>
#include <memory>
#include <new>
#include <vector>

// Editor storage. Physics, brushes and small or highly occupied layers stay
// contiguous. A copied sparse grid shares only immutable blocks with its peer.
class CTileGrid
{
	static constexpr size_t SIDE = 16;
	using CTiles = std::array<CTile, SIDE * SIDE>;
	class CBlock
	{
	public:
		CTiles m_aTiles;
		bool m_Frozen = false;
	};

	std::vector<CTile> m_vDense;
	std::vector<std::shared_ptr<CBlock>> m_vpBlocks;
	size_t m_Width = 0;
	size_t m_Height = 0;
	CTile m_Default{};

	size_t Columns() const { return (m_Width + SIDE - 1) / SIDE; }
	size_t BlockIndex(size_t x, size_t y) const { return y / SIDE * Columns() + x / SIDE; }
	static size_t Offset(size_t x, size_t y) { return y % SIDE * SIDE + x % SIDE; }

	static bool Equal(CTile A, CTile B)
	{
		return A.m_Index == B.m_Index && A.m_Flags == B.m_Flags && A.m_Skip == B.m_Skip && A.m_MustBe0 == B.m_MustBe0;
	}

	CTiles &EditBlock(size_t Index)
	{
		auto &pBlock = m_vpBlocks[Index];
		if(!pBlock)
		{
			pBlock = std::make_shared<CBlock>();
			pBlock->m_aTiles.fill(m_Default);
		}
		else if(pBlock->m_Frozen)
		{
			auto pCopy = std::make_shared<CBlock>();
			pCopy->m_aTiles = pBlock->m_aTiles;
			pBlock = std::move(pCopy);
		}
		return pBlock->m_aTiles;
	}

	void InitSparse(size_t Width, size_t Height)
	{
		m_Width = Width;
		m_Height = Height;
		m_vpBlocks.resize(Columns() * ((Height + SIDE - 1) / SIDE));
	}

	void CopyRows(CTile *pDest) const
	{
		for(size_t y = 0; y < m_Height; ++y)
			for(size_t x = 0; x < m_Width; x += SIDE)
			{
				const auto &pBlock = m_vpBlocks[BlockIndex(x, y)];
				const size_t Count = std::min(SIDE, m_Width - x);
				CTile *pRow = pDest + y * m_Width + x;
				if(pBlock)
					std::copy_n(pBlock->m_aTiles.data() + Offset(x, y), Count, pRow);
				else
					std::fill_n(pRow, Count, m_Default);
			}
	}

public:
	CTileGrid() = default;
	explicit CTileGrid(size_t Count) :
		m_vDense(Count) {}
	CTileGrid(const CTileGrid &Other) :
		m_vDense(Other.m_vDense),
		m_vpBlocks(Other.m_vpBlocks),
		m_Width(Other.m_Width),
		m_Height(Other.m_Height),
		m_Default(Other.m_Default)
	{
		// The editor freezes each block before publishing it. A worker may
		// release its snapshot at any time. An observed use_count of one
		// would not synchronize a subsequent write with that worker.
		for(const auto &pBlock : m_vpBlocks)
			if(pBlock && !pBlock->m_Frozen)
				pBlock->m_Frozen = true;
	}
	CTileGrid(CTileGrid &&) noexcept = default;
	CTileGrid &operator=(CTileGrid &&) noexcept = default;
	CTileGrid &operator=(const CTileGrid &Other)
	{
		return *this = CTileGrid(Other);
	}

	bool IsSparse() const { return !m_vpBlocks.empty(); }

	void Load(const CTile *pData, size_t Width, size_t Height)
	{
		const size_t Count = Width * Height;
		if(Count < 65536)
		{
			*this = CTileGrid();
			m_vDense.assign(pData, pData + Count);
			return;
		}

		CTileGrid Grid;
		Grid.InitSparse(Width, Height);
		size_t Used = 0;
		for(size_t y = 0; y < Height; ++y)
			for(size_t x = 0; x < Width; x += SIDE)
			{
				const CTile *pRow = pData + y * Width + x;
				const size_t Length = std::min(SIDE, Width - x);
				if(std::all_of(pRow, pRow + Length, [](CTile Tile) { return Equal(Tile, {}); }))
					continue;
				const size_t Index = Grid.BlockIndex(x, y);
				if(!Grid.m_vpBlocks[Index] && ++Used * SIDE * SIDE >= Count * 3 / 4)
				{
					*this = CTileGrid();
					m_vDense.assign(pData, pData + Count);
					return;
				}
				std::copy_n(pRow, Length, Grid.EditBlock(Index).data() + Offset(x, y));
			}
		*this = std::move(Grid);
	}

	const CTile &At(size_t Index) const
	{
		if(!IsSparse())
			return m_vDense[Index];
		const size_t x = Index % m_Width;
		const size_t y = Index / m_Width;
		const auto &pBlock = m_vpBlocks[BlockIndex(x, y)];
		return pBlock ? pBlock->m_aTiles[Offset(x, y)] : m_Default;
	}

	const CTile &operator[](size_t Index) const { return At(Index); }
	CTile &operator[](size_t Index)
	{
		if(!IsSparse())
			return m_vDense[Index];
		const size_t x = Index % m_Width;
		const size_t y = Index / m_Width;
		return EditBlock(BlockIndex(x, y))[Offset(x, y)];
	}

	void Set(size_t Index, CTile Tile)
	{
		if(!Equal(At(Index), Tile))
			(*this)[Index] = Tile;
	}

	// Only whole-layer operations such as rotation need contiguous storage.
	CTile *Data()
	{
		if(IsSparse())
		{
			m_vDense.resize(m_Width * m_Height);
			CopyRows(m_vDense.data());
			m_vpBlocks.clear();
			m_vpBlocks.shrink_to_fit();
		}
		return m_vDense.data();
	}

	std::shared_ptr<const void> SnapshotData() const
	{
		if(!IsSparse())
			return nullptr;
		std::shared_ptr<CTile[]> pTiles(new(std::nothrow) CTile[m_Width * m_Height]);
		if(pTiles)
			CopyRows(pTiles.get());
		return pTiles;
	}

	void Resize(int OldWidth, int OldHeight, int Width, int Height)
	{
		CTileGrid Result;
		if(IsSparse())
			Result.InitSparse(Width, Height);
		else
			Result.m_vDense.resize((size_t)Width * Height);
		const int CopyWidth = std::min(OldWidth, Width);
		for(int y = 0; y < std::min(OldHeight, Height); y++)
		{
			if(!IsSparse())
				std::copy_n(m_vDense.data() + (size_t)y * OldWidth, CopyWidth, Result.m_vDense.data() + (size_t)y * Width);
			else
				for(int x = 0; x < CopyWidth; x++)
					Result.Set((size_t)y * Width + x, At((size_t)y * OldWidth + x));
		}
		*this = std::move(Result);
	}

	void PrepareForSave(const unsigned char *pFlags)
	{
		auto Normalize = [pFlags](CTile &Tile) {
			Tile.m_Flags &= TILEFLAG_XFLIP | TILEFLAG_YFLIP | TILEFLAG_ROTATE;
			if(pFlags)
				Tile.m_Flags |= pFlags[Tile.m_Index];
		};
		for(auto &Tile : m_vDense)
			Normalize(Tile);

		// Even an empty tile may acquire the opaque flag for image tile 0.
		Normalize(m_Default);
		for(size_t i = 0; i < m_vpBlocks.size(); ++i)
		{
			if(!m_vpBlocks[i])
				continue;
			// Repeated saves of an unchanged layer must not detach its blocks.
			const auto &pBlock = m_vpBlocks[i];
			if(pBlock->m_Frozen && std::all_of(pBlock->m_aTiles.begin(), pBlock->m_aTiles.end(), [&](CTile Tile) {
				   const auto Flags = Tile.m_Flags;
				   Normalize(Tile);
				   return Tile.m_Flags == Flags;
			   }))
				continue;
			CTiles &Block = EditBlock(i);
			for(auto &Tile : Block)
				Normalize(Tile);
			if(std::all_of(Block.begin(), Block.end(), [this](CTile Tile) { return Equal(Tile, m_Default); }))
				m_vpBlocks[i].reset();
		}
	}
};

#endif
