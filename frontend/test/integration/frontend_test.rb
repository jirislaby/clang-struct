require "test_helper"

class FrontendTest < ActionDispatch::IntegrationTest
  def member_rows
    css_select("table.structs tbody tr td:first-child a:first-child").map(&:text)
  end

  test "pages render" do
    [ root_path, structs_path, struct_path(1), members_path,
      members_path(unused: 1, nopacked: 1, nomacro: 1, noreserved: 1, noimplicit: 1),
      struct_use_path(1, 4) ].each do |path|
      get path
      assert_response :success, path
    end
  end

  test "struct shows nested members in source order" do
    get struct_path(1)
    assert_equal %w[a <unnamed> u1 b named n1 __pad], member_rows
    # nested ones are indented (8 &nbsp; per level)
    u1 = css_select("table.structs tbody tr td:first-child").find { |td| td.text.include?("u1") }
    assert_match(/\A\u00A0{8}u1/, u1.text.strip)
  end

  test "records from one macro expansion do not multiply" do
    get struct_path(4)
    assert_equal %w[<unnamed> <unnamed> named a], member_rows
  end

  test "struct of a nested record shows only its members" do
    get struct_path(3)
    assert_equal %w[n1], member_rows
  end

  test "nested record links to its ancestors" do
    get struct_path(6)
    assert_select "h1 .backlink a", 2
    assert_select "h1 .backlink a[href=?]", struct_path(4), text: "struct M"
    assert_select "h1 .backlink a[href=?]", struct_path(5), text: "union <anonymous>"
    assert_match(/› struct {…} named/, css_select("h1").text.squish)

    get struct_path(1)
    assert_select "h1 .backlink", 0
  end

  test "names from typedefs and declarators are marked" do
    get structs_path
    rows = css_select("table.structs tbody tr td:first-child").map { |td| td.text.squish }
    assert_includes rows, "struct X (src)"
    assert_includes rows, "union {…} named (src)"
    assert_includes rows, "typedef struct {…} foo_t (src)"
    assert_includes rows, "union <anonymous> (src)"

    get struct_path(3)
    assert_select "title", "union {…} named – clang-struct"

    get members_path(filter_struct: "named")
    assert_select "td", text: /union {…} named/
  end

  test "title is escaped" do
    get struct_path(2)
    assert_select "title", "union <anonymous> – clang-struct"
    assert_no_match(/<title>union <anonymous>/, response.body)
  end

  test "source links fall back to sha" do
    get structs_path
    assert_select "a[href=?]",
      "https://git.kernel.org/pub/scm/linux/kernel/git/torvalds/linux.git/tree/include/x.h?id=0123456789ab#n1"
  end

  test "source links without any run" do
    Run.delete_all
    get structs_path
    assert_response :success
    assert_select "a[href=?]",
      "https://git.kernel.org/pub/scm/linux/kernel/git/torvalds/linux.git/tree/include/x.h#n1"
  end

  test "unused members exclude reserved" do
    get members_path(unused: 1)
    assert_select "td a", text: "__pad"
    get members_path(unused: 1, noreserved: 1)
    assert_select "td a", text: "__pad", count: 0
    assert_select "td a", text: "a"
  end

  test "negative page is the first page" do
    get members_path(page: -1)
    assert_select "strong", "0-11/11"
    assert_select ".prev_next a", text: "[Prev]", count: 0
  end

  test "access radio reflects the filter" do
    get struct_use_path(1, 4)
    assert_select "input[type=radio][checked]", 1
    assert_select "input#access_any[checked]"
    assert_select "strong", "0-2/2"

    get struct_use_path(1, 4, access: "store")
    assert_select "input[type=radio][checked]", 1
    assert_select "input#access_store[checked]"
    assert_select "strong", "0-1/1"
  end
end
