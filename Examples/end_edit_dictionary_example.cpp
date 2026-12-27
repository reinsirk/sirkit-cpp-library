// SPDX-License-Identifier: CC0-1.0
#include "../String/End_Edit_Dictionary.cpp"

#include <cassert>

int main()
{
    sirkit::EndEditDictionary words;
    assert(!words.nearest("kite"));
    words.insert("kitten"); // ID 0
    words.insert("k");      // ID 1

    // 削除と追加がともに1なら、3文字削除するだけで "k" になる。
    const auto unit = words.nearest("kite");
    assert((unit == sirkit::EndEditMatch{1, 1, 3}));

    // 削除が2なら、末尾の e を削除して ten を加えると費用5で "kitten" になる。
    const auto weighted = words.nearest_then_insert("kite", 2, 1);
    assert((weighted == sirkit::EndEditMatch{0, 3, 5}));
    assert((words.nearest("kite") == sirkit::EndEditMatch{2, 4, 0}));
}
