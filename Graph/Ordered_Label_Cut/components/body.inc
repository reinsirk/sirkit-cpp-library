#ifndef SIRKIT_ORDERED_LABEL_CUT_DEFINED
#define SIRKIT_ORDERED_LABEL_CUT_DEFINED

struct OrderedLabelCutResult
{
    std::int64_t cost;
    std::vector<int> labels;
};

class OrderedLabelCut
{
    struct Variable
    {
        int first, count, fixed = -1;

        int node(int level) const noexcept
        {
            return first + level - 1;
        }
    };

    // toが負なら単項、さらにfromも負なら定数。
    struct Term
    {
        int from, to;
        std::int64_t cost;
    };
    std::vector<Variable> vars_;
    std::vector<Term> terms_;
    std::vector<std::pair<int, int>> implications_;
    int total_ = 0;

    const Variable &variable(std::size_t i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= vars_.size())
        {
            throw std::out_of_range("OrderedLabelCut: variable index");
        }
#endif
        return vars_[i];
    }

    static std::int64_t difference(std::int64_t x, std::int64_t y)
    {
        // 差は符号なしで計算し、被減数と減数の符号が異なるときだけ符号反転を調べる。
        const auto z = static_cast<std::int64_t>(static_cast<std::uint64_t>(x) - static_cast<std::uint64_t>(y));
        if (((x ^ y) & (x ^ z)) < 0)
        {
            throw std::overflow_error("OrderedLabelCut: difference overflow");
        }
        return z;
    }

    // 各項の寄与は64ビット以下。1項16バイト以上なので、全項の和も符号付き128ビットに収まる。
#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    using Wide = __int128_t;
#else
    struct Wide
    {
        std::int64_t high;
        std::uint64_t low;

        constexpr Wide(std::int64_t value = 0) noexcept
            : high(value >> 63), low(static_cast<std::uint64_t>(value))
        {
        }

        friend constexpr Wide operator+(Wide a, Wide b) noexcept
        {
            a.low += b.low;
            a.high += b.high + (a.low < b.low);
            return a;
        }

        friend constexpr Wide operator-(Wide a, Wide b) noexcept
        {
            a.high -= b.high + (a.low < b.low);
            a.low -= b.low;
            return a;
        }

        friend constexpr bool operator<(Wide a, Wide b) noexcept
        {
            return a.high < b.high || (a.high == b.high && a.low < b.low);
        }

        friend constexpr bool operator==(Wide a, Wide b) noexcept
        {
            return a.high == b.high && a.low == b.low;
        }

        explicit constexpr operator std::int64_t() const noexcept
        {
            return static_cast<std::int64_t>(low);
        }
    };
#endif
    static std::int64_t narrow(Wide value)
    {
        if (value < Wide(std::numeric_limits<std::int64_t>::min()) || Wide(std::numeric_limits<std::int64_t>::max()) < value)
        {
            throw std::overflow_error("OrderedLabelCut: cost overflow");
        }
        return static_cast<std::int64_t>(value);
    }

    template <class Append>
    void append(Append body)
    {
        const auto saved = terms_.size();
        try
        {
            body();
        }
        catch (...)
        {
            terms_.resize(saved);
            throw;
        }
    }

    void add(int from, int to, std::int64_t cost)
    {
        if (cost != 0)
        {
            terms_.push_back({from, to, cost});
        }
    }

    template <class Cost>
    static bool diagonal_minimum(int count, Cost &cost)
    {
        const std::int64_t base = cost(0, 0);
        for (int a = 1; a < count; ++a)
        {
            if (cost(a, a) != base || cost(a, a - 1) < base || cost(a - 1, a) < base)
            {
                return false;
            }
        }
        return true;
    }

    // a行目と直前の行との差を、0列目からstop-1列目まで調べる。差の減少分を辺にする。
    template <class Cost>
    void add_row(Variable x, Variable y, int a, int stop, int last, Cost &cost)
    {
        std::int64_t previous = difference(cost(a, 0), cost(a - 1, 0));
        for (int b = 1; b < stop; ++b)
        {
            const auto current = difference(cost(a, b), cost(a - 1, b));
#ifndef SKIP_RUNTIME_CHECKS
            if (current > previous)
            {
                throw std::invalid_argument("OrderedLabelCut: not Monge");
            }
#endif
            add(x.node(a), y.node(b), difference(previous, current));
            previous = current;
        }
        add(x.node(a), last, previous);
    }

public:
    explicit OrderedLabelCut(const std::vector<int> &counts)
    {
        vars_.reserve(counts.size());
        for (int count : counts)
        {
            if (count < 1 || count - 1 > std::numeric_limits<int>::max() - 2 - total_)
            {
                throw std::length_error("OrderedLabelCut: invalid label count");
            }
            vars_.push_back({total_, count});
            total_ += count - 1;
        }
    }

    OrderedLabelCut(const OrderedLabelCut &) = default;
    OrderedLabelCut(OrderedLabelCut &&other) noexcept
    {
        vars_.swap(other.vars_);
        terms_.swap(other.terms_);
        implications_.swap(other.implications_);
        std::swap(total_, other.total_);
    }

    OrderedLabelCut &operator=(OrderedLabelCut other) noexcept
    {
        vars_.swap(other.vars_);
        terms_.swap(other.terms_);
        implications_.swap(other.implications_);
        std::swap(total_, other.total_);
        return *this;
    }

    template <class Cost>
    void add_unary(std::size_t i, Cost cost)
    {
        using Value = std::remove_cvref_t<decltype(cost(0))>;
        static_assert(std::is_integral_v<Value> && std::is_signed_v<Value> && sizeof(Value) <= 8);
        const auto x = variable(i);
        append([&]
               {
                   std::int64_t previous = cost(0);
                   add(-1, -1, previous);
                   for (int a = 1; a < x.count; ++a)
                   {
                       const std::int64_t current = cost(a);
                       add(x.node(a), -1, difference(current, previous));
                       previous = current;
                   }
               });
    }

    template <class Cost>
    void add_pairwise(std::size_t i, std::size_t j, Cost cost)
    {
        using Value = std::remove_cvref_t<decltype(cost(0, 0))>;
        static_assert(std::is_integral_v<Value> && std::is_signed_v<Value> && sizeof(Value) <= 8);
        const auto x = variable(i), y = variable(j);
        if (i == j)
        {
            add_unary(i, [&](int a)
                      {
                          return cost(a, a);
                      });
            return;
        }
        append([&]
               {
                   // 対角成分が共通の最小値なら、単項を増やさず二つの三角形を独立に表せる。
                   if (x.count == y.count && diagonal_minimum(x.count, cost))
                   {
                       add(-1, -1, cost(0, 0));
                       auto transpose = [&](int a, int b)
                       {
                           return cost(b, a);
                       };
                       for (int a = 1; a < x.count; ++a)
                       {
                           add_row(x, y, a, a, y.node(a), cost);
                           add_row(y, x, a, a, x.node(a), transpose);
                       }
                       return;
                   }
                   add_unary(j, [&](int b)
                             {
                                 return cost(0, b);
                             });
                   for (int a = 1; a < x.count; ++a)
                   {
                       add_row(x, y, a, y.count, -1, cost);
                   }
               });
    }

    void add_absolute_difference(std::size_t i, std::size_t j, std::int64_t weight = 1)
    {
        auto x = variable(i), y = variable(j);
#ifndef SKIP_RUNTIME_CHECKS
        if (weight < 0)
        {
            throw std::invalid_argument("OrderedLabelCut: negative weight");
        }
#endif
        if (i == j || weight == 0)
        {
            return;
        }
        if (x.count > y.count)
        {
            std::swap(x, y);
        }
        append([&]
               {
                   for (int a = 1; a < x.count; ++a)
                   {
                       add(x.node(a), y.node(a), weight);
                       add(y.node(a), x.node(a), weight);
                   }
                   for (int a = x.count; a < y.count; ++a)
                   {
                       add(y.node(a), -1, weight);
                   }
               });
    }

    void fix(std::size_t i, int label)
    {
        const auto x = variable(i);
#ifndef SKIP_RUNTIME_CHECKS
        if (label < 0 || label >= x.count)
        {
            throw std::out_of_range("OrderedLabelCut: label");
        }
#endif
        if (x.fixed >= 0 && x.fixed != label)
        {
            throw std::domain_error("OrderedLabelCut: conflicting labels");
        }
        vars_[i].fixed = label;
    }

    void add_implication(std::size_t i, int a, std::size_t j, int b)
    {
        const auto x = variable(i), y = variable(j);
#ifndef SKIP_RUNTIME_CHECKS
        if (a < 1 || a >= x.count || b < 1 || b >= y.count)
        {
            throw std::out_of_range("OrderedLabelCut: threshold");
        }
#endif
        implications_.emplace_back(x.node(a), y.node(b));
    }

    OrderedLabelCutResult solve() const
    {
        std::vector<int> labels;
        labels.reserve(vars_.size());
        if (terms_.empty() && implications_.empty())
        {
            for (auto x : vars_)
            {
                labels.push_back(std::max(0, x.fixed));
            }
            return {0, std::move(labels)};
        }
        // 固定変数のしきい値は真偽が決まっているので、グラフから除く。
        constexpr int kFalse = -2, kTrue = -1;
        std::vector<int> id(total_);
        int nodes = 0;
        for (auto x : vars_)
        {
            for (int a = 1; a < x.count; ++a)
            {
                id[x.node(a)] = x.fixed < 0 ? nodes++ : (a <= x.fixed ? kTrue : kFalse);
            }
        }
        TwoVariableSubmodularOpt<> cut(nodes);
        for (auto [from, to] : implications_)
        {
            const int u = id[from], v = id[to];
            if (u >= 0 && v >= 0)
            {
                cut.add_psp_constraint(u, v);
            }
            else if (u == kTrue && v == kFalse)
            {
                throw std::domain_error("OrderedLabelCut: conflicting implication");
            }
            else if (u == kTrue && v >= 0)
            {
                cut.force(v, true);
            }
            else if (u >= 0 && v == kFalse)
            {
                cut.force(u, false);
            }
        }
        // 同じしきい値にかかる費用は、固定した端点の分も含めて合算する。
        Wide offset = 0;
        std::vector<Wide> linear(nodes);
        for (auto [from, to, cost] : terms_)
        {
            const int u = from < 0 ? kTrue : id[from];
            const int v = to < 0 ? kFalse : id[to];
            if (u >= 0 && v >= 0)
            {
                cut.add_psp_penalty(u, v, cost);
            }
            else if (u == kTrue && v == kFalse)
            {
                offset = offset + cost;
            }
            else if (u == kTrue && v >= 0)
            {
                offset = offset + cost;
                linear[v] = linear[v] - cost;
            }
            else if (u >= 0 && v == kFalse)
            {
                linear[u] = linear[u] + cost;
            }
        }
        if (cut.edge_count() == 0)
        {
            // 制約や二項が残らなければ、各変数の累積和が最小になる最初の位置を選ぶ。
            for (auto x : vars_)
            {
                int label = std::max(0, x.fixed);
                if (x.fixed < 0)
                {
                    Wide prefix = 0, best = 0;
                    for (int a = 1; a < x.count; ++a)
                    {
                        prefix = prefix + linear[id[x.node(a)]];
                        if (prefix < best)
                        {
                            best = prefix;
                            label = a;
                        }
                    }
                    offset = offset + best;
                }
                labels.push_back(label);
            }
            return {narrow(offset), std::move(labels)};
        }
        for (auto x : vars_)
        {
            if (x.fixed < 0)
            {
                for (int a = 2; a < x.count; ++a)
                {
                    cut.add_psp_constraint(id[x.node(a)], id[x.node(a - 1)]);
                }
            }
        }
        // 流量は2^64-1未満。二値ソルバが「流量 + INT64_MIN」を符号付き64ビットで返せるようにする。
        constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
        constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
        cut.add_constant(kMin);
        for (int v = 0; v < nodes; ++v)
        {
            Wide amount = linear[v];
            if (amount == 0)
            {
                continue;
            }
            const bool negative = amount < 0;
            if (negative)
            {
                offset = offset + amount;
                amount = Wide(0) - amount;
            }
            // 負の係数では、しきい値を満たさなかったときに絶対値を払う。
            auto charge = [&](std::int64_t cost)
            {
                cut.add_single_cost(v, negative ? cost : 0, negative ? 0 : cost);
            };
            if (Wide(kMax) < amount)
            {
                charge(kMax);
                amount = amount - kMax;
            }
            charge(narrow(amount));
        }
        auto [value, selected] = cut.solve_with_assignment();
        for (auto x : vars_)
        {
            int label = x.fixed;
            if (label < 0)
            {
                label = 0;
                while (label + 1 < x.count && selected[id[x.node(label + 1)]])
                {
                    ++label;
                }
            }
            labels.push_back(label);
        }
        return {narrow(offset + value - kMin), std::move(labels)};
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
