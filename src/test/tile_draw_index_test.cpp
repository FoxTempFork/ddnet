#include <game/map/tile_draw_index.h>

#include <gtest/gtest.h>

TEST(TileDrawIndex, VisibleRanges)
{
	CTileDrawIndex Index;
	for(int Width : {1, 31, 32, 33, 63, 64, 65, 255, 256, 257})
	{
		const int Height = 5;
		Index.Init(Width * Height);
		// Empty, full, partial, both borders, then another empty row.
		const auto Draw = [Width](int x, int y) {
			return y == 1 || (y == 2 && x % 3 == 0) || (y == 3 && (x == 0 || x == Width - 1));
		};
		for(int y = 0; y < Height; ++y)
		{
			for(int x = 0; x < Width; ++x)
			{
				if(Draw(x, y))
					Index.MarkDraw(y * Width + x);
			}
		}
		Index.Finish();

		unsigned int FirstIndex = 0;
		for(int y = 0; y < Height; ++y)
		{
			for(int Left = 0; Left <= Width; ++Left)
			{
				unsigned int Count = 0;
				for(int Right = Left; Right <= Width; ++Right)
				{
					const auto Range = Index.IndexRange(y * Width + Left, y * Width + Right);
					ASSERT_EQ(Range.m_FirstIndex, FirstIndex);
					ASSERT_EQ(Range.m_IndexCount, Count);
					if(Right < Width && Draw(Right, y))
						Count += 6;
				}
				if(Left < Width && Draw(Left, y))
					FirstIndex += 6;
			}
		}
	}
}
