#include "test.h"

#include <base/mem.h>

#include <engine/shared/datafile.h>
#include <engine/storage.h>

#include <game/map/tile_grid.h>

#include <gtest/gtest.h>

#include <memory>
#include <vector>

TEST(TileGrid, EditEraseHistoryAndSave)
{
	constexpr int Width = 257;
	constexpr int Height = 259;
	constexpr int Cells = Width * Height;
	constexpr size_t Bytes = Cells * sizeof(CTile);
	auto pStorage = CreateLocalStorage();
	ASSERT_NE(pStorage, nullptr);
	for(bool Dense : {false, true})
	{
		CTestInfo Info;
		std::vector<CTile> vExpected(Cells, Dense ? CTile{1, 0, 0, 0} : CTile{});
		// Individually nonzero bytes in otherwise empty blocks, including
		// the partial last block. A test of the tile index alone loses them.
		vExpected[32] = {0, TILEFLAG_ROTATE, 0, 0};
		vExpected[48] = {0, 0, 19, 0};
		vExpected.back() = {0, 0, 0, 123};
		CTileGrid Grid;
		Grid.Load(vExpected.data(), Width, Height);
		ASSERT_EQ(Grid.IsSparse(), !Dense);
		for(int y : {15, 16})
			for(int x : {15, 16})
			{
				const int i = y * Width + x;
				const CTile Brush{7, TILEFLAG_XFLIP | TILEFLAG_OPAQUE, 3, 42};
				Grid.Set(i, Brush);
				vExpected[i] = Brush;
			}

		const CTileGrid Painted = Grid;
		constexpr int Index = Width * 16 + 16;
		Grid.Set(Index, {});
		const CTileGrid Erased = Grid;
		Grid = Painted;
		EXPECT_EQ(Grid.At(Index).m_Index, 7);
		Grid = Erased;
		EXPECT_EQ(Grid.At(Index).m_Index, 0);
		vExpected[Index] = {};

		unsigned char aFlags[256] = {};
		aFlags[0] = TILEFLAG_OPAQUE;
		Grid.PrepareForSave(aFlags);
		for(auto &Tile : vExpected)
		{
			Tile.m_Flags &= TILEFLAG_XFLIP | TILEFLAG_YFLIP | TILEFLAG_ROTATE;
			Tile.m_Flags |= aFlags[Tile.m_Index];
		}

		CDataFileWriter Writer;
		ASSERT_TRUE(Writer.Open(pStorage.get(), Info.m_aFilename));
		if(Grid.IsSparse())
		{
			ASSERT_EQ(Writer.AddDataDeferred(Bytes, [Grid] { return Grid.SnapshotData(); }), 0);
		}
		else
		{
			ASSERT_EQ(Writer.AddData(Bytes, Grid.Data()), 0);
		}

		// Continue editing and resize before the worker reads its snapshot.
		Grid.Set(32, {});
		Grid[48].m_Skip = 0;
		Grid.Resize(Width, Height, Width + 1, Height + 1);
		EXPECT_EQ(Grid.At(Width).m_Flags, 0);
		EXPECT_EQ(Grid.At((Height - 1) * (Width + 1) + Width - 1).m_MustBe0, 123);
		Grid.Resize(Width + 1, Height + 1, Width, Height);
		EXPECT_EQ(Grid.At(32).m_Flags, 0);
		EXPECT_EQ(Grid.At(48).m_Skip, 0);

		CDataFileWriter Job(std::move(Writer));
		ASSERT_TRUE(Job.TryFinish());
		CDataFileReader Reader;
		ASSERT_TRUE(Reader.Open(pStorage.get(), Info.m_aFilename, IStorage::TYPE_ALL));
		const auto *pTiles = static_cast<const CTile *>(Reader.GetData(0));
		ASSERT_NE(pTiles, nullptr);
		ASSERT_EQ(Reader.GetDataSize(0), (int)Bytes);
		EXPECT_EQ(mem_comp(pTiles, vExpected.data(), Bytes), 0);
		CTileGrid Reopened;
		Reopened.Load(pTiles, Width, Height);
		Reader.Close();
		EXPECT_EQ(mem_comp(Reopened.Data(), vExpected.data(), Bytes), 0);
		pStorage->RemoveFile(Info.m_aFilename, IStorage::TYPE_SAVE);
	}
}
