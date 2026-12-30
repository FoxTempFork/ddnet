#include "tile_draw_index.h"

#include <engine/graphics.h>

#include <algorithm>
#include <limits>

void CTileDrawIndex::Init(size_t Width, size_t Height)
{
	// The extra cell stores the number of drawn tiles in the entire row.
	m_Stride = Width + 1;
	m_vRowStarts.assign(Height, 0);
	m_vOffsets8.assign(Height * m_Stride, 0);
	m_vOffsets16 = std::vector<uint16_t>{};
}

void CTileDrawIndex::MarkDraw(size_t x, size_t y)
{
	uint8_t &Marked = m_vOffsets8[y * m_Stride + x + 1];
	m_vRowStarts[y] += 1 - Marked;
	Marked = 1;
}

template<typename T>
static void BuildOffsets(size_t Stride, std::vector<uint32_t> &vRowStarts, const std::vector<uint8_t> &vMarked, std::vector<T> &vOffsets)
{
	uint32_t Total = 0;
	for(size_t y = 0; y < vRowStarts.size(); ++y)
	{
		const uint32_t RowCount = vRowStarts[y];
		vRowStarts[y] = Total;
		Total += RowCount;

		uint32_t Offset = 0;
		const size_t Row = y * Stride;
		for(size_t x = 0; x < Stride; ++x)
		{
			Offset += vMarked[Row + x];
			vOffsets[Row + x] = static_cast<T>(Offset);
		}
	}
}

void CTileDrawIndex::Finish()
{
	// Sparse rows fit in a byte even when the map itself is very wide.
	if(std::any_of(m_vRowStarts.begin(), m_vRowStarts.end(), [](uint32_t Count) { return Count > std::numeric_limits<uint8_t>::max(); }))
	{
		m_vOffsets16.resize(m_vOffsets8.size());
		BuildOffsets(m_Stride, m_vRowStarts, m_vOffsets8, m_vOffsets16);
		m_vOffsets8 = std::vector<uint8_t>{};
	}
	else
	{
		BuildOffsets(m_Stride, m_vRowStarts, m_vOffsets8, m_vOffsets8);
	}
}

template<typename T>
static void AppendDrawsImpl(size_t Stride, const std::vector<uint32_t> &vRowStarts, const std::vector<T> &vOffsets, size_t X0, size_t X1, size_t Y0, size_t Y1, std::vector<STileLayerDrawInfo> &vDraws)
{
	for(size_t y = Y0; y < Y1; ++y)
	{
		const size_t Row = y * Stride;
		const uint32_t First = vOffsets[Row + X0];
		const uint32_t Count = vOffsets[Row + X1] - First;
		if(Count > 0)
			vDraws.push_back({6 * (vRowStarts[y] + First), 6 * Count, (float)y});
	}
}

void CTileDrawIndex::AppendDraws(size_t X0, size_t X1, size_t Y0, size_t Y1, std::vector<STileLayerDrawInfo> &vDraws) const
{
	if(m_vOffsets16.empty())
		AppendDrawsImpl(m_Stride, m_vRowStarts, m_vOffsets8, X0, X1, Y0, Y1, vDraws);
	else
		AppendDrawsImpl(m_Stride, m_vRowStarts, m_vOffsets16, X0, X1, Y0, Y1, vDraws);
}
