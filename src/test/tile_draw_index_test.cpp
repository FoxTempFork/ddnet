#include <engine/graphics.h>

#include <game/map/tile_draw_index.h>
#include <game/mapitems.h>

#include <gtest/gtest.h>

TEST(TileDrawIndex, VisibleRows)
{
	CTileDrawIndex Index;
	constexpr size_t Height = 5;
	for(size_t Width : {1, 31, 32, 33, 65, 255, 256, 257, 65})
	{
		Index.Init(Width, Height);
		std::vector<uint32_t> vPrefix(Width * Height + 1);
		// Empty, full, partial, both borders, then another empty row.
		for(size_t y = 0; y < Height; ++y)
		{
			for(size_t x = 0; x < Width; ++x)
			{
				const bool Draw = y == 1 || (y == 2 && x % 3 == 0) || (y == 3 && (x == 0 || x == Width - 1));
				if(Draw)
				{
					Index.MarkDraw(x, y);
					Index.MarkDraw(x, y); // Marking is idempotent.
				}
				const size_t Cell = y * Width + x;
				vPrefix[Cell + 1] = vPrefix[Cell] + (Draw ? 6 : 0);
			}
		}
		Index.Finish();
		std::vector<STileLayerDrawInfo> vDraws;
		for(size_t X0 = 0; X0 <= Width; ++X0)
		{
			for(size_t X1 = X0; X1 <= Width; ++X1)
			{
				for(size_t Y0 = 0; Y0 < Height; ++Y0)
				{
					vDraws.clear();
					Index.AppendDraws(X0, X1, Y0, Height, vDraws);
					size_t DrawIndex = 0;
					for(size_t y = Y0; y < Height; ++y)
					{
						const uint32_t First = vPrefix[y * Width + X0];
						const uint32_t Count = vPrefix[y * Width + X1] - First;
						if(Count == 0)
							continue;
						ASSERT_LT(DrawIndex, vDraws.size());
						EXPECT_EQ(vDraws[DrawIndex].m_FirstIndex, First);
						EXPECT_EQ(vDraws[DrawIndex].m_IndexCount, Count);
						EXPECT_EQ(vDraws[DrawIndex].m_Y, (float)y);
						++DrawIndex;
					}
					EXPECT_EQ(DrawIndex, vDraws.size());
				}
			}
		}
	}
}

TEST(TileDrawIndex, WideRows)
{
	CTileDrawIndex Index;
	constexpr size_t Width = MAX_TILE_LAYER_DIMENSION;
	// Check both offset widths, including the 255/256 boundary and the map limit.
	for(size_t Count : {size_t{0}, size_t{255}, size_t{256}, Width, size_t{255}})
	{
		Index.Init(Width, 3);
		for(size_t x = 0; x < Count; ++x)
			Index.MarkDraw(x, 0);
		Index.MarkDraw(Width - 1, 2);
		Index.Finish();
		std::vector<STileLayerDrawInfo> vDraws;
		Index.AppendDraws(0, Width, 0, 3, vDraws);
		ASSERT_EQ(vDraws.size(), Count ? 2u : 1u);
		if(Count)
		{
			EXPECT_EQ(vDraws.front().m_FirstIndex, 0u);
			EXPECT_EQ(vDraws.front().m_IndexCount, Count * 6);
			EXPECT_EQ(vDraws.front().m_Y, 0.0f);
		}
		EXPECT_EQ(vDraws.back().m_FirstIndex, Count * 6);
		EXPECT_EQ(vDraws.back().m_IndexCount, 6u);
		EXPECT_EQ(vDraws.back().m_Y, 2.0f);
	}
}
