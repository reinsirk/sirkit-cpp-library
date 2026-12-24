// SPDX-License-Identifier: CC0-1.0
#include "../String/Edit_Distance.cpp"
#include <cassert>
#include <string_view>

int main()
{
    const std::string_view source = "kitten", target = "sitting";
    assert(sirkit::edit_distance(source, target) == 3);
    assert(!sirkit::edit_distance_at_most(source, target, 2));
    assert(sirkit::edit_distance_at_most(source, target, 3) == 3);

    const auto alignment = sirkit::edit_alignment(source, target);
    assert(alignment.distance == 3);
    assert(alignment.steps.front() == sirkit::EditAction::kReplace);
    assert(alignment.steps.back() == sirkit::EditAction::kInsert);
}
