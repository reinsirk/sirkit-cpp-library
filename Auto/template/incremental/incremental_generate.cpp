// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。brute と窓の例を設定し、更新と集計を行う Window を生成する。
// 生成した incremental.hpp は incremental_solution.cpp で使う。このファイルは提出しない。
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/incremental.hpp>

#include <array>
#include <iostream>
#include <span>
#include <vector>

namespace synth = sirkit::synthesis;
using Field = sirkit::ModInt998244353;

// 窓の総和。求めたい値に合わせてこの関数と入力例を変更する。
Field brute(std::span<const Field> values)
{
    Field sum = 0;
    for (auto x : values)
        sum += x;
    return sum;
}

int main()
{
    const std::vector<std::vector<Field>> samples{{}, {1}, {8}, {-5, 1}, {2, 3, 4}};
    const std::vector<std::vector<Field>> validation{{2, 4, 6}, {-3}, {4, 0, -2, 1}};
    const auto result = synth::synthesize_incremental<Field>(samples, validation, brute);
    if (!result)
    {
        std::cerr << "No matching incremental model.\n";
        return 1;
    }

    const auto &model = result->model;
    std::cout << R"cpp(// SPDX-License-Identifier: CC0-1.0
#pragma once
#include <atcoder/modint.hpp>
#include <deque>
#include <optional>
#include <stdexcept>

namespace sirkit_synthesized
{
)cpp";
    std::cout << "using Field = atcoder::static_modint<" << Field::mod() << ">;\n";
    std::cout << R"cpp(
class Window
{
    std::deque<Field> queue_;
    Field sum_ = 0, squares_ = 0;

public:
    void push_back(Field x)
    {
        queue_.push_back(x);
        sum_ += x;
        squares_ += x * x;
    }

    void pop_front()
    {
        if (queue_.empty()) return;
        const auto x = queue_.front();
        queue_.pop_front();
        sum_ -= x;
        squares_ -= x * x;
    }

    void slide(Field x)
    {
        if (queue_.empty()) throw std::out_of_range("slide on empty window");
        push_back(x);
        pop_front();
    }

    std::optional<Field> value() const
    {
)cpp";
    if (const auto empty = model.evaluate({}))
        std::cout << "        if (queue_.empty()) return Field(" << empty->val() << ");\n";
    else
        std::cout << "        if (queue_.empty()) return std::nullopt;\n";
    std::cout << "        Field answer = 0;\n";
    constexpr std::array factors{"Field(queue_.size())", "sum_", "squares_"};
    for (const auto &term : model.terms())
    {
        std::cout << "        answer += Field(" << term.coefficient.val() << ")";
        for (std::size_t i = 0; i < factors.size(); ++i)
            for (unsigned j = 0; j < term.powers[i]; ++j)
                std::cout << " * " << factors[i];
        std::cout << ";\n";
    }
    if (model.denominator_power() != 0)
    {
        std::cout << "        const Field count(queue_.size());\n"
                     "        if (count == 0) throw std::domain_error(\"zero denominator\");\n"
                     "        answer /= count.pow(" << model.denominator_power() << ");\n";
    }
    std::cout << "        return answer;\n    }\n};\n} // namespace sirkit_synthesized\n";
}
