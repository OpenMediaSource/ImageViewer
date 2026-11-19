#include "test.h"

#include "job_utils.h"

using namespace Application;

TEST(JobUtilsRename, ExpandsNameAndPaddedIndex)
{
    EXPECT_EQ("photo_0007",
        ExpandRenameTemplate("{name}_{index}", "photo", 7, 4));
    EXPECT_EQ("7-photo",
        ExpandRenameTemplate("{index}-{name}", "photo", 7, 0));
}

TEST(JobUtilsRename, LeavesUnknownPlaceholdersUntouched)
{
    EXPECT_EQ("photo-{other}",
        ExpandRenameTemplate("{name}-{other}", "photo", 1, 4));
}

TEST(JobUtilsRename, AppendsNumberBeforeExtension)
{
    EXPECT_EQ("photo_1.jpg", AppendRenameNumber("photo.jpg", 1));
    EXPECT_EQ("photo_2", AppendRenameNumber("photo", 2));
    EXPECT_EQ("photo.tar_1.gz", AppendRenameNumber("photo.tar.gz", 1));
}

TEST(JobUtilsRename, KeepsSourceExtensionCase)
{
    EXPECT_EQ(".JPG", SourceExtensionWithDot("photo.JPG"));
    EXPECT_EQ("", SourceExtensionWithDot("photo"));
}

TEST(JobUtilsRename, ValidatesCommonWindowsNames)
{
    EXPECT_EQ(RENAME_NAME_OK, ValidateRenameFileName("photo.jpg"));
    EXPECT_EQ(RENAME_NAME_EMPTY, ValidateRenameFileName(""));
    EXPECT_EQ(RENAME_NAME_INVALID_CHAR,
        ValidateRenameFileName("bad?.jpg"));
    EXPECT_EQ(RENAME_NAME_TRAILING_DOT_OR_SPACE,
        ValidateRenameFileName("trail."));
    EXPECT_EQ(RENAME_NAME_TRAILING_DOT_OR_SPACE,
        ValidateRenameFileName("trail "));
    EXPECT_EQ(RENAME_NAME_RESERVED, ValidateRenameFileName("CON.txt"));
    EXPECT_EQ(RENAME_NAME_RESERVED, ValidateRenameFileName("CON .txt"));
    EXPECT_EQ(RENAME_NAME_RESERVED, ValidateRenameFileName("lpt1"));
    EXPECT_EQ(RENAME_NAME_TOO_LONG,
        ValidateRenameFileName(std::string(256, 'a')));
}

TEST(JobUtilsRename, NormalizesPathForComparison)
{
#ifdef _WIN32
    EXPECT_EQ("a\\b\\photo.jpg",
        NormalizePathForCompare("./A/B/photo.JPG"));
#else
    EXPECT_EQ("A/B/photo.JPG",
        NormalizePathForCompare("./A/B/photo.JPG"));
#endif
}
