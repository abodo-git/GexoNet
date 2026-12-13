/* The folder the database lives in is made with a path function, not a shell.
 * A path is a file name, and file names can contain characters a shell would
 * read as its own instructions, so the two cases here are the ordinary path and
 * a path with a single quote in it. */
#include "common/file_paths.h"

#include "test_util.h"

#include <filesystem>
#include <string>

namespace {

std::filesystem::path TempBase() {
  const std::filesystem::path base =
      std::filesystem::temp_directory_path() / "gx-file-paths-test";
  std::error_code ignored;
  std::filesystem::remove_all(base, ignored);
  return base;
}

}  // namespace

TEST(creates_every_missing_folder_that_holds_the_file) {
  const std::filesystem::path base = TempBase();
  const std::string path = (base / "a" / "b" / "c" / "gexonet.db").string();
  gx::EnsureParentDirectory(path);
  CHECK(std::filesystem::is_directory(base / "a" / "b" / "c"));
  CHECK(!std::filesystem::exists(base / "a" / "b" / "c" / "gexonet.db"));
  std::error_code ignored;
  std::filesystem::remove_all(base, ignored);
}

TEST(a_quote_in_the_path_is_part_of_the_name) {
  const std::filesystem::path base = TempBase();
  /* mkdir -p '<base>/it's here' would have made "<base>/its here" and then read
   * the rest of the line as another command. */
  const std::string path = (base / "it's here" / "gexonet.db").string();
  gx::EnsureParentDirectory(path);
  CHECK(std::filesystem::is_directory(base / "it's here"));
  CHECK(!std::filesystem::exists(base / "its here"));
  std::error_code ignored;
  std::filesystem::remove_all(base, ignored);
}

TEST(a_path_with_no_folder_is_left_alone) {
  gx::EnsureParentDirectory("gexonet.db");
  CHECK(true);
}
