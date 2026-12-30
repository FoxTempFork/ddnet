#include "test.h"

#include <engine/shared/datafile.h>
#include <engine/storage.h>

#include <game/mapitems_ex.h>

#include <gtest/gtest.h>

#include <memory>

TEST(Datafile, ExtendedType)
{
	std::unique_ptr<IStorage> pStorage = CreateLocalStorage();
	ASSERT_NE(pStorage, nullptr) << "Error creating local storage";

	CTestInfo Info;

	CMapItemTest ItemTest;
	ItemTest.m_Version = 1;
	ItemTest.m_aFields[0] = 1234;
	ItemTest.m_aFields[1] = 5678;
	ItemTest.m_Field3 = 9876;
	ItemTest.m_Field4 = 5432;

	{
		CDataFileWriter Writer;
		ASSERT_TRUE(Writer.Open(pStorage.get(), Info.m_aFilename));

		Writer.AddItem(MAPITEMTYPE_TEST, 0x8000, sizeof(ItemTest), &ItemTest);

		Writer.Finish();
	}

	{
		CDataFileReader Reader;
		ASSERT_TRUE(Reader.Open(pStorage.get(), Info.m_aFilename, IStorage::TYPE_ALL));

		int Start, Num;
		Reader.GetType(MAPITEMTYPE_TEST, &Start, &Num);
		EXPECT_EQ(Num, 1);

		int Index = Reader.FindItemIndex(MAPITEMTYPE_TEST, 0x8000);
		EXPECT_EQ(Start, Index);
		ASSERT_GE(Index, 0);
		ASSERT_EQ(Reader.GetItemSize(Index), (int)sizeof(ItemTest));

		int Type, Id;
		const CMapItemTest *pTest = (const CMapItemTest *)Reader.GetItem(Index, &Type, &Id);
		EXPECT_EQ(pTest, Reader.FindItem(MAPITEMTYPE_TEST, 0x8000));
		EXPECT_EQ(Type, MAPITEMTYPE_TEST);
		EXPECT_EQ(Id, 0x8000);

		EXPECT_EQ(pTest->m_Version, ItemTest.m_Version);
		EXPECT_EQ(pTest->m_aFields[0], ItemTest.m_aFields[0]);
		EXPECT_EQ(pTest->m_aFields[1], ItemTest.m_aFields[1]);
		EXPECT_EQ(pTest->m_Field3, ItemTest.m_Field3);
		EXPECT_EQ(pTest->m_Field4, ItemTest.m_Field4);

		Reader.Close();
	}

	if(!HasFailure())
	{
		pStorage->RemoveFile(Info.m_aFilename, IStorage::TYPE_SAVE);
	}
}

TEST(Datafile, StringData)
{
	std::unique_ptr<IStorage> pStorage = CreateLocalStorage();
	ASSERT_NE(pStorage, nullptr) << "Error creating local storage";

	CTestInfo Info;

	{
		CDataFileWriter Writer;
		ASSERT_TRUE(Writer.Open(pStorage.get(), Info.m_aFilename));

		EXPECT_EQ(Writer.AddDataString(""), -1); // Empty string is not added
		EXPECT_EQ(Writer.AddDataString("Abc"), 0);
		EXPECT_EQ(Writer.AddDataString("DDNet最好了"), 1);
		EXPECT_EQ(Writer.AddDataString("aβい🐘"), 2);
		EXPECT_EQ(Writer.AddData(3, "Abc"), 3); // Not zero-terminated
		EXPECT_EQ(Writer.AddData(7, "foo\0bar"), 4); // Early zero-terminator
		EXPECT_EQ(Writer.AddData(5, "xyz\xff\0"), 5); // Truncated UTF-8
		EXPECT_EQ(Writer.AddData(4, "XYZ\xff"), 6); // Truncated UTF-8 and not zero-terminated

		Writer.Finish();
	}

	{
		CDataFileReader Reader;
		ASSERT_TRUE(Reader.Open(pStorage.get(), Info.m_aFilename, IStorage::TYPE_ALL));

		EXPECT_EQ(Reader.GetDataString(-1000), nullptr);
		EXPECT_STREQ(Reader.GetDataString(-1), "");
		EXPECT_STREQ(Reader.GetDataString(0), "Abc");
		EXPECT_STREQ(Reader.GetDataString(1), "DDNet最好了");
		EXPECT_STREQ(Reader.GetDataString(2), "aβい🐘");
		EXPECT_EQ(Reader.GetDataString(3), nullptr);
		EXPECT_EQ(Reader.GetDataString(4), nullptr);
		EXPECT_EQ(Reader.GetDataString(5), nullptr);
		EXPECT_EQ(Reader.GetDataString(6), nullptr);
		EXPECT_EQ(Reader.GetDataString(1000), nullptr);

		Reader.Close();
	}

	if(!HasFailure())
	{
		pStorage->RemoveFile(Info.m_aFilename, IStorage::TYPE_SAVE);
	}
}

TEST(Datafile, ImmediateCompression)
{
	std::unique_ptr<IStorage> pStorage = CreateLocalStorage();
	ASSERT_NE(pStorage, nullptr);
	CTestInfo Info;
	{
		CDataFileWriter Writer;
		char aInput[] = "first";
		EXPECT_FALSE(Writer.AddDataImmediate(1, nullptr));
		EXPECT_FALSE(Writer.AddDataImmediate(0, aInput));
		ASSERT_TRUE(Writer.AddDataImmediate(sizeof(aInput), aInput));
		aInput[0] = 'F';
		EXPECT_EQ(Writer.AddDataString(aInput), 1);
		ASSERT_TRUE(Writer.AddDataImmediate(sizeof(aInput), aInput));
		ASSERT_TRUE(Writer.Open(pStorage.get(), Info.m_aFilename));
		Writer.Finish();
	}

	CDataFileReader Reader;
	ASSERT_TRUE(Reader.Open(pStorage.get(), Info.m_aFilename, IStorage::TYPE_ALL));
	ASSERT_EQ(Reader.NumData(), 3);
	EXPECT_STREQ(Reader.GetDataString(0), "first");
	EXPECT_STREQ(Reader.GetDataString(1), "First");
	EXPECT_STREQ(Reader.GetDataString(2), "First");
	Reader.UnloadData(0);
	EXPECT_STREQ(Reader.GetDataString(0), "first");
	Reader.Close();
	if(!HasFailure())
		pStorage->RemoveFile(Info.m_aFilename, IStorage::TYPE_SAVE);
}

TEST(Datafile, ZeroedBlocks)
{
	std::unique_ptr<IStorage> pStorage = CreateLocalStorage();
	ASSERT_NE(pStorage, nullptr);
	CTestInfo Info;
	{
		CDataFileWriter Writer;
		ASSERT_TRUE(Writer.Open(pStorage.get(), Info.m_aFilename));
		EXPECT_EQ(Writer.AddDataZeroed(1), 0);
		EXPECT_EQ(Writer.AddDataString("layer"), 1);
		EXPECT_EQ(Writer.AddDataZeroed(65537), 2);
		CDataFileWriter Job(std::move(Writer));
		Job.Finish();
	}

	CDataFileReader Reader;
	ASSERT_TRUE(Reader.Open(pStorage.get(), Info.m_aFilename, IStorage::TYPE_ALL));
	ASSERT_EQ(Reader.NumData(), 3);
	ASSERT_EQ(Reader.GetDataSize(0), 1);
	EXPECT_STREQ(Reader.GetDataString(0), "");
	EXPECT_STREQ(Reader.GetDataString(1), "layer");
	ASSERT_EQ(Reader.GetDataSize(2), 65537);
	const auto *pBytes = static_cast<const unsigned char *>(Reader.GetData(2));
	ASSERT_NE(pBytes, nullptr);
	for(int i = 0; i < 65537; ++i)
		ASSERT_EQ(pBytes[i], 0);
	Reader.Close();
	if(!HasFailure())
		pStorage->RemoveFile(Info.m_aFilename, IStorage::TYPE_SAVE);
}

TEST(Datafile, DeferredData)
{
	auto pStorage = CreateLocalStorage();
	CTestInfo Info;
	CDataFileWriter Writer;
	auto pValue = std::make_shared<int>(123);
	std::weak_ptr<int> Lifetime = pValue;
	EXPECT_EQ(Writer.AddDataDeferred(0, [pValue] { return pValue; }), -1);
	EXPECT_EQ(Writer.AddDataDeferred(sizeof(int), [pValue] { return pValue; }), 0);
	pValue.reset();
	ASSERT_FALSE(Lifetime.expired());
	CDataFileWriter Job(std::move(Writer));
	ASSERT_TRUE(Job.Open(pStorage.get(), Info.m_aFilename));
	ASSERT_TRUE(Job.TryFinish());
	EXPECT_TRUE(Lifetime.expired());

	CDataFileReader Reader;
	ASSERT_TRUE(Reader.Open(pStorage.get(), Info.m_aFilename, IStorage::TYPE_ALL));
	ASSERT_NE(Reader.GetData(0), nullptr);
	EXPECT_EQ(*static_cast<const int *>(Reader.GetData(0)), 123);
	Reader.Close();

	CDataFileWriter Failed;
	ASSERT_TRUE(Failed.Open(pStorage.get(), Info.m_aFilename));
	EXPECT_EQ(Failed.AddDataDeferred(1, [] { return std::shared_ptr<const void>(); }), 0);
	EXPECT_FALSE(Failed.TryFinish());
	pStorage->RemoveFile(Info.m_aFilename, IStorage::TYPE_SAVE);
}
