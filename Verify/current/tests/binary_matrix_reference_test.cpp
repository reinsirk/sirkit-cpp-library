// SPDX-License-Identifier: CC0-1.0
namespace sirkit {}
using namespace sirkit;
#ifndef SIRKIT_BINARY_MATRIX_SOURCE
#define SIRKIT_BINARY_MATRIX_SOURCE "../../../Math/Binary_Matrix.cpp"
#endif
#include SIRKIT_BINARY_MATRIX_SOURCE
#include <array>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <random>
#include <set>
using Bytes=std::vector<std::vector<std::uint8_t>>;
std::uint64_t checks=0;std::mt19937_64 engine(149534745106ULL);
void require(bool value){++checks;if(!value){std::cerr<<"failed check "<<checks<<'\n';std::abort();}}
template<class F>void rejected(F f){bool caught=false;try{f();}catch(const std::exception&){caught=true;}require(caught);}
std::size_t rng(std::size_t n){return static_cast<std::size_t>(engine()%n);}
BinaryMatrix packed(const Bytes&a,std::size_t cols){BinaryMatrix result(a.size(),cols);for(std::size_t i=0;i<a.size();++i)for(std::size_t j=0;j<cols;++j)result.set(i,j,a[i][j]);return result;}
Bytes unpacked(const BinaryMatrix&a){Bytes r(a.rows(),std::vector<std::uint8_t>(a.cols()));for(std::size_t i=0;i<a.rows();++i)for(std::size_t j=0;j<a.cols();++j)r[i][j]=a.test(i,j);return r;}
void compare(const BinaryMatrix&a,const Bytes&b,std::size_t cols){require(a.rows()==b.size()&&a.cols()==cols);require(a.empty()==(b.empty()||cols==0));for(std::size_t i=0;i<b.size();++i){auto words=a.row_words(i);require(words.size()==cols/64+(cols%64!=0));for(std::size_t j=0;j<cols;++j){require(a(i,j)==static_cast<bool>(b[i][j]));require(((words[j/64]>>(j%64))&1)==b[i][j]);}if(cols%64)require((words.back()>>(cols%64))==0);}}
std::size_t naive_rank(Bytes a,std::size_t cols){std::size_t rank=0;for(std::size_t col=0;col<cols&&rank<a.size();++col){std::size_t pivot=rank;while(pivot<a.size()&&!a[pivot][col])++pivot;if(pivot==a.size())continue;std::swap(a[pivot],a[rank]);for(auto row=rank+1;row<a.size();++row)if(a[row][col])for(std::size_t j=0;j<cols;++j)a[row][j]^=a[rank][j];++rank;}return rank;}
Bytes product(const Bytes&a,const Bytes&b,std::size_t k){Bytes result(a.size(),std::vector<std::uint8_t>(k));for(std::size_t i=0;i<a.size();++i)for(std::size_t j=0;j<k;++j)for(std::size_t x=0;x<b.size();++x)result[i][j]^=a[i][x]&b[x][j];return result;}
std::vector<std::uint8_t> naive_apply(const Bytes&a,const std::vector<std::uint8_t>&x){std::vector<std::uint8_t> r(a.size());for(std::size_t i=0;i<a.size();++i)for(std::size_t j=0;j<x.size();++j)r[i]^=a[i][j]&x[j];return r;}
void solution_case(const BinaryMatrix&a,const Bytes&naive,std::size_t cols,const std::vector<std::uint8_t>&rhs,bool enumerate){
 const auto before=a;const auto answer=a.solve(rhs);require(a==before);const auto rank=naive_rank(naive,cols);
 std::set<std::vector<std::uint8_t>> exact;
 if(enumerate){for(std::uint64_t mask=0;mask<(std::uint64_t{1}<<cols);++mask){std::vector<std::uint8_t>x(cols);for(std::size_t j=0;j<cols;++j)x[j]=static_cast<std::uint8_t>((mask>>j)&1);if(naive_apply(naive,x)==rhs)exact.insert(x);}require(answer.has_value()==!exact.empty());}
 if(!answer)return;
 require(answer->particular.size()==cols);require(naive_apply(naive,answer->particular)==rhs);require(answer->kernel.rows()==cols-rank&&answer->kernel.cols()==cols);require(answer->pivot_columns.size()==rank);require(std::is_sorted(answer->pivot_columns.begin(),answer->pivot_columns.end()));auto kernel=unpacked(answer->kernel);require(naive_rank(kernel,cols)==cols-rank);
 for(const auto&row:kernel)require(naive_apply(naive,row)==std::vector<std::uint8_t>(naive.size()));
 if(enumerate){std::set<std::vector<std::uint8_t>> actual;for(std::uint64_t mask=0;mask<(std::uint64_t{1}<<kernel.size());++mask){auto x=answer->particular;for(std::size_t i=0;i<kernel.size();++i)if((mask>>i)&1)for(std::size_t j=0;j<cols;++j)x[j]^=kernel[i][j];actual.insert(x);}require(actual==exact);std::vector<std::size_t> pivots;std::size_t old_rank=0;for(std::size_t prefix=1;prefix<=cols;++prefix){auto r=naive_rank(naive,prefix);if(r>old_rank)pivots.push_back(prefix-1);old_rank=r;}require(pivots==answer->pivot_columns);}
 auto copy=*answer;require(copy.kernel==answer->kernel&&copy.particular==answer->particular);auto* alias=&copy;copy=*alias;copy=std::move(*alias);auto moved=std::move(copy);require(copy.particular.empty()&&copy.kernel.rows()==0&&copy.kernel.cols()==0&&copy.pivot_columns.empty());copy=std::move(moved);require(moved.particular.empty()&&moved.kernel.empty()&&moved.pivot_columns.empty());require(copy.particular==answer->particular);
}
void small_exhaustive(){
 for(std::size_t r=0;r<=3;++r)for(std::size_t c=0;c<=3;++c)for(std::uint64_t mask=0;mask<(std::uint64_t{1}<<(r*c));++mask){
  Bytes naive(r,std::vector<std::uint8_t>(c));for(std::size_t i=0;i<r;++i)for(std::size_t j=0;j<c;++j)naive[i][j]=static_cast<std::uint8_t>((mask>>(i*c+j))&1);auto a=packed(naive,c);compare(a,naive,c);std::set<std::vector<std::uint8_t>> row_span;for(std::uint64_t subset=0;subset<(std::uint64_t{1}<<r);++subset){std::vector<std::uint8_t>x(c);for(std::size_t i=0;i<r;++i)if((subset>>i)&1)for(std::size_t j=0;j<c;++j)x[j]^=naive[i][j];row_span.insert(x);}std::size_t rank=0;while((std::size_t{1}<<rank)<row_span.size())++rank;require(a.rank()==rank);
  auto transposed=a.transpose();require(transposed.transpose()==a);for(std::size_t i=0;i<r;++i)for(std::size_t j=0;j<c;++j)require(transposed.test(j,i)==static_cast<bool>(naive[i][j]));
  for(std::uint64_t b=0;b<(std::uint64_t{1}<<r);++b){std::vector<std::uint8_t>rhs(r);for(std::size_t i=0;i<r;++i)rhs[i]=static_cast<std::uint8_t>((b>>i)&1);solution_case(a,naive,c,rhs,true);}
  if(r==c){require(a.determinant()==(rank==r));auto inv=a.inverse();require(inv.has_value()==(rank==r));if(inv){require(a**inv==BinaryMatrix::identity(r));require(*inv*a==BinaryMatrix::identity(r));}require(a.pow(0)==BinaryMatrix::identity(r));require(a.pow(1)==a);require(a.pow(2)==a*a);require(a.pow(3)==a*a*a);}
 }
}
void random_cases(){
 const std::array<std::size_t,12> sizes{0,1,2,3,31,63,64,65,127,128,129,257};
 for(int trial=0;trial<160;++trial){std::size_t r=rng(16),c=sizes[rng(sizes.size())];Bytes n(r,std::vector<std::uint8_t>(c));for(auto&row:n)for(auto&bit:row)bit=static_cast<std::uint8_t>(rng(2));auto a=packed(n,c);
  for(int step=0;step<35;++step){if(r){auto i=rng(r),j=rng(r);if(rng(3)==0){a.swap_rows(i,j);std::swap(n[i],n[j]);}else{auto start=rng(c+1);a.xor_rows(i,j,start);for(std::size_t col=start;col<c;++col)n[i][col]^=n[j][col];}if(c){auto col=rng(c);if(rng(2)){a.flip(i,col);n[i][col]^=1;}else{bool value=rng(2);a.set(i,col,value);n[i][col]=value;}}}compare(a,n,c);}
  require(a.rank()==naive_rank(n,c));auto b=a;require((a+b).rank()==0);require((a^b)==(a+b));b+=b;require(b==BinaryMatrix(r,c));b=a;b^=b;require(b==BinaryMatrix(r,c));require(a.transpose().transpose()==a);
  std::vector<std::uint8_t>x(c);for(auto&v:x)v=static_cast<std::uint8_t>(rng(2));auto rhs=naive_apply(n,x);solution_case(a,n,c,rhs,c<=8);if(r){rhs[rng(r)]^=1;solution_case(a,n,c,rhs,c<=8);}
  auto copy=a;auto* alias=&copy;copy=*alias;copy=std::move(*alias);require(copy==a);auto moved=std::move(copy);require(copy.rows()==0&&copy.cols()==0);copy.reset(2,3);copy=std::move(moved);require(moved.empty()&&copy==a);swap(copy,moved);require(copy.empty()&&moved==a);moved.clear();require(moved.rows()==0&&moved.cols()==0);
 }
 for(int trial=0;trial<100;++trial){const auto r=rng(9),m=trial<8?std::array<std::size_t,8>{0,1,63,64,65,4095,4096,4097}[static_cast<std::size_t>(trial)]:rng(130),c=rng(10);Bytes a(r,std::vector<std::uint8_t>(m)),b(m,std::vector<std::uint8_t>(c));for(auto&row:a)for(auto&x:row)x=static_cast<std::uint8_t>(rng(2));for(auto&row:b)for(auto&x:row)x=static_cast<std::uint8_t>(rng(2));auto pa=packed(a,m),pb=packed(b,c);auto expected=product(a,b,c);compare(pa.multiply(pb),expected,c);require(pa*pb==pa.multiply(pb));pa*=pb;compare(pa,expected,c);}
 for(const std::size_t n:{1U,63U,64U,65U,129U}){auto p=BinaryMatrix(n,n);for(std::size_t i=0;i<n;++i)p.set(i,(i+1)%n);require(p.rank()==n&&p.determinant());auto inv=p.inverse();require(inv&&*inv*p==BinaryMatrix::identity(n));const auto k=std::numeric_limits<std::uint64_t>::max();auto q=p.pow(k);for(std::size_t i=0;i<n;++i)for(std::size_t j=0;j<n;++j)require(q(i,j)==(j==(i+k%n)%n));auto self=p;self*=self;require(self==p*p);}
}
void boundaries(){
 BinaryMatrix empty;require(empty.determinant());require(empty.inverse().has_value());require(empty.pow(UINT64_MAX)==empty);require(empty.solve({}).has_value());BinaryMatrix wide(0,SIZE_MAX),tall(SIZE_MAX,0);require(wide.rank()==0&&tall.rank()==0);require(wide.transpose()==tall);require((wide*tall)==empty);require(tall.row_words(SIZE_MAX-1).empty());rejected([&]{wide.solve({});});rejected([&]{empty.reset(SIZE_MAX,65);});require(empty.rows()==0&&empty.cols()==0);
 BinaryMatrix zero_columns(3,0);require(zero_columns.solve(std::vector<std::uint8_t>{0,0,0}).has_value());require(!zero_columns.solve(std::vector<std::uint8_t>{0,1,0}));
#ifndef SKIP_RUNTIME_CHECKS
 BinaryMatrix a(2,65),b(2,64);auto old=a;rejected([&]{a.set(2,0);});rejected([&]{a.test(0,65);});rejected([&]{a.flip(0,SIZE_MAX);});rejected([&]{a.row_words(2);});rejected([&]{a.swap_rows(0,2);});rejected([&]{a.xor_rows(0,1,66);});rejected([&]{a+=b;});rejected([&]{a*=b;});rejected([&]{a.determinant();});rejected([&]{a.inverse();});rejected([&]{a.pow(0);});rejected([&]{a.solve(std::vector<std::uint8_t>{0});});rejected([&]{a.solve(std::vector<std::uint8_t>{0,2});});require(a==old);rejected([&]{zero_columns.solve(std::vector<std::uint8_t>{2,0,0});});require(!zero_columns.solve(std::vector<std::uint8_t>{1,2,0}));BinaryMatrix z(0,1);rejected([&]{z.determinant();});rejected([&]{z.inverse();});rejected([&]{z.pow(0);});
#endif
}
void row_strings()
{
    for (std::size_t cols : {0U, 1U, 7U, 8U, 9U, 63U, 64U, 65U, 129U})
    {
        auto matrix = BinaryMatrix(2, cols);
        std::string bits(cols, '1');
        matrix.set_row(0, bits).set_row(1, bits);
        for (unsigned mask = 0; mask < 256; ++mask)
        {
            for (std::size_t j = 0; j < cols; ++j)
                bits[j] = ((mask >> (j % 8)) & 1U) ? '1' : '0';
            require(&matrix.set_row(1, bits) == &matrix);
            require(matrix.row_string(1) == bits);
            for (std::size_t j = 0; j < cols; ++j)
                require(matrix.test(0, j) && matrix.test(1, j) == (bits[j] == '1'));
            if (cols % 64) require((matrix.row_words(1).back() >> (cols % 64)) == 0);
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    auto matrix = BinaryMatrix::identity(65);
    const auto original = matrix;
    rejected([&] { matrix.row_string(65); });
    rejected([&] { matrix.set_row(65, std::string(65, '0')); });
    rejected([&] { matrix.set_row(0, std::string(64, '1')); });
    rejected([&] { matrix.set_row(0, std::string(66, '1')); });
    rejected([&] { matrix.set_row(0, std::string(64, '1') + "x"); });
    require(matrix == original);
#endif
}
void block_products()
{
    // The long product crosses two words, a 16-bit group and a final partial group.
    // A repeated set of input rows keeps the independent reference small.
    for (auto [r, m, k] : {std::array{1535U, 64U, 449U}, {1536U, 64U, 448U},
                           {1536U, 63U, 449U}, {1536U, 64U, 449U}, {1537U, 159U, 4097U},
                           {1023U, 512U, 961U}, {1024U, 512U, 961U}, {1536U, 511U, 961U}, {1536U, 512U, 960U}, {1536U, 512U, 961U},
                           {1537U, 593U, 1025U}, {1537U, 4177U, 1025U}})
    {
        Bytes a(16, std::vector<std::uint8_t>(m)), b(m, std::vector<std::uint8_t>(k));
        for (auto &row : a) for (auto &x : row) x = static_cast<std::uint8_t>(rng(2));
        for (auto &row : b) for (auto &x : row) x = static_cast<std::uint8_t>(rng(2));
        std::fill(a[0].begin(), a[0].end(), 0);
        std::fill(a[1].begin(), a[1].end(), 1);
        const auto expected = packed(product(a, b, k), k);
        const auto pattern = packed(a, m);
        BinaryMatrix left(r, m);
        for (unsigned i = 0; i < r; ++i) left.set_row(i, pattern.row_string(i % a.size()));
        const auto result = left * packed(b, k);
        for (unsigned i = 0; i < r; ++i)
            require(result.row_string(i) == expected.row_string(i % a.size()));
    }
    // At 512 inner bits the budget is two exceptions per row. Cross it on
    // the last row only. The remaining 17 bits must contribute exactly once.
    {
        constexpr unsigned r = 1024, m = 529, k = 963;
        Bytes a(4, std::vector<std::uint8_t>(m)), b(m, std::vector<std::uint8_t>(k));
        for (unsigned i = 0; i < a.size(); ++i)
        {
            std::fill_n(a[i].begin(), 512, i % 2);
            a[i][0] ^= 1;
            a[i][511] ^= 1;
            a[i][512 + i] = 1;
            a[i][528] = 1;
        }
        for (unsigned i = 0; i < m; ++i)
            for (unsigned j = 0; j < k; ++j)
                b[i][j] = ((i + 1) * (j + 3) % 101) < 45;
        BinaryMatrix left(r, m);
        const auto pattern = packed(a, m), right = packed(b, k);
        for (unsigned i = 0; i < r; ++i) left.set_row(i, pattern.row_string(i % a.size()));
        const auto expected = packed(product(a, b, k), k);
        const auto result = left * right;
        for (unsigned i = 0; i < r; ++i) require(result.row_string(i) == expected.row_string(i % a.size()));
        left.flip(r - 1, 256);
        auto adjusted = result;
        for (unsigned j = 0; j < k; ++j) if (b[256][j]) adjusted.flip(r - 1, j);
        require(left * right == adjusted);
    }
    // Exercise the row/column thresholds, partial inner words and short final tiles.
    using Shape = std::array<std::size_t, 3>;
    for (auto [r, m, k] : {Shape{3, 4097, 1}, Shape{63, 129, 65}, Shape{64, 15, 16}, Shape{64, 16, 16},
                           Shape{65, 17, 15}, Shape{65, 17, 16}, Shape{64, 63, 129},
                           Shape{64, 64, 4095}, Shape{65, 65, 4096}, Shape{64, 83, 4097}})
    {
        Bytes a(r, std::vector<std::uint8_t>(m)), b(m, std::vector<std::uint8_t>(k));
        for (auto &row : a)
            for (auto &x : row) x = static_cast<std::uint8_t>(rng(2));
        for (auto &row : b)
            for (auto &x : row) x = static_cast<std::uint8_t>(rng(2));
        std::fill(a[0].begin(), a[0].end(), 0);
        std::fill(a[1].begin(), a[1].end(), 1);
        const auto left = packed(a, m), right = packed(b, k);
        const auto expected = product(a, b, k);
        compare(left * right, expected, k);
        compare(left, a, m);
        compare(right, b, k);
    }
}
void determinant_panels() {
    // 32列の境界、64文字の一括変換と端数、最後の支点の欠落。
    for (std::size_t n : {511u, 512u, 513u, 543u, 544u, 545u, 639u, 640u, 641u}) {
        BinaryMatrix m(n, n);
        for (std::size_t i = 0; i < n; ++i) {
            std::string bits(n, '0');
            bits[i] = '1';
            for (std::size_t j = 0; j < i; ++j) bits[j] = rng(2) ? '1' : '0';
            m.set_row(n - 1 - i, bits);
            require(m.row_string(n - 1 - i) == bits);
        }
        require(m.determinant());
        m.flip(0, n - 1);
        require(!m.determinant());
    }
    // 直接加算から表へ切り替えた後にも、更新不要の行と4表すべてを使う行を置く。
    for (std::size_t count : {1u, 63u, 64u, 65u}) {
        auto m = BinaryMatrix::identity(577);
        for (std::size_t i = 0; i < count; ++i) m.set(i + 32, i % 32);
        for (std::size_t i = 0; i < 32; ++i) m.set(576, i);
        require(m.determinant());
        m.xor_rows(31, 31);
        require(!m.determinant());
    }
}
void block_elimination() {
    BinaryMatrix wide(512, 521);
    for (std::size_t i = 0; i < 512; ++i) wide.set(i, i, true);
    wide.set(0, 520, true);
    require(wide.rank() == 512);
    for (std::size_t rows : {511u, 512u, 513u}) {
        for (std::size_t cols : {63u, 64u, 65u, 73u}) {
            Bytes a(rows, std::vector<std::uint8_t>(cols));
            for (auto& row : a) for (std::size_t j = 0; j < cols; ++j)
                if (j < 16 || j >= 24) row[j] = static_cast<std::uint8_t>(rng(2));
            for (auto& row : a) row[3] = row[1] ^ row[2];
            auto m = packed(a, cols);
            require(m.rank() == naive_rank(a, cols));
            const auto rhs = naive_apply(a, std::vector<std::uint8_t>(cols, 1));
            solution_case(m, a, cols, rhs, false);
            const auto sol = m.solve(rhs);
            require(sol.has_value());
            std::vector<std::size_t> expected;
            for (std::size_t j = 0; j < cols; ++j)
                if (j != 3 && (j < 16 || j >= 24)) expected.push_back(j);
            require(sol->pivot_columns == expected);
        }
    }
    // 2語ずつの更新で端数がある幅とない幅。行加算の逆操作は列加算になる。
    for (std::size_t n : {575u, 576u, 577u}) {
        auto m = BinaryMatrix::identity(n), inv = m;
        for (std::size_t i = 0; i < 8 * n; ++i) {
            const auto a = rng(n), b = (a + 1 + rng(n - 1)) % n;
            m.xor_rows(a, b);
            for (std::size_t j = 0; j < n; ++j)
                if (inv.test(j, a)) inv.flip(j, b);
        }
        require(m.determinant());
        require(m.inverse() == inv);
        m.xor_rows(n - 1, n - 1);
        require(!m.determinant());
        require(!m.inverse());
    }
    // 右の支点から左の8行を経由して上の行へ伝わる項も含めて検査する。
    for (std::size_t size : {512u, 513u, 519u, 520u, 521u, 527u}) {
        auto upper = BinaryMatrix::identity(size);
        for (std::size_t i = 8; i < size; ++i) upper.set(i - 8, i);
        auto expected = BinaryMatrix::identity(size);
        for (std::size_t i = 0; i < size; ++i)
            for (auto j = i + 8; j < size; j += 8) expected.set(i, j);
        require(upper.inverse() == expected);
        upper.set(3, 3, false);
        require(!upper.inverse());
    }
    auto dense = BinaryMatrix::identity(512);
    for (std::size_t i = 1; i < 512; ++i) dense.set(i, 0);
    require(dense.inverse() == dense);
    // 最初の支点を遠くから取り、次の8列では探索範囲が縮む。
    // L は対角以下がすべて1。Lの逆は対角とその直下だけが1。
    for (std::size_t last : {63u, 64u, 65u, 255u, 512u}) {
        auto lower = BinaryMatrix::identity(513);
        auto expected = BinaryMatrix::identity(513);
        for (std::size_t i = 1; i < 513; ++i) {
            lower.xor_rows(i, i - 1);
            expected.set(i, i - 1);
        }
        // Lの列交換に対しては逆行列の行を交換する。
        for (std::size_t i = 0; i < last; ++i) lower.flip(i, 0).flip(i, last);
        expected.swap_rows(0, last);
        require(lower.inverse() == expected);
    }
    // 後退代入を直接行う場合と表を使う場合の境界。非対角部分の2乗は0。
    for (std::size_t k : {15u, 16u, 17u}) {
        auto strip = BinaryMatrix::identity(521);
        for (std::size_t i = 0; i < k; ++i)
            for (std::size_t j = k; j < 521; ++j) strip.set(i, j);
        require(strip.inverse() == strip);
    }
    // 先頭行だけに非対角成分がある。支点の下を消す必要がなく、逆行列は自分自身。
    auto top = BinaryMatrix::identity(512);
    for (std::size_t i = 1; i < 512; ++i) top.set(0, i);
    require(top.inverse() == top);
    auto sparse = BinaryMatrix::identity(512);
    sparse.set(500, 509);
    require(sparse.inverse() == sparse);
    // 逆順に現れる支点、行の入れ替え、最後の半端なブロックを同時に通す。
    constexpr std::size_t n = 513;
    auto m = BinaryMatrix::identity(n);
    for (std::size_t i = 1; i < n; ++i) m.xor_rows(i, i - 1);
    for (std::size_t i = 0; i < n / 2; ++i) m.swap_rows(i, n - 1 - i);
    require(m.determinant());
    auto inv = m.inverse();
    require(inv && m * *inv == BinaryMatrix::identity(n) && *inv * m == BinaryMatrix::identity(n));
    m.xor_rows(0, 0);
    require(!m.inverse() && m.rank() == n - 1);
    std::vector<std::uint8_t> rhs(n);
    rhs[0] = 1;
    require(!m.solve(rhs));
}
void streamed_rank() {
    for (std::size_t cols : {0u, 1u, 3u, 63u, 64u, 65u, 129u}) {
        for (std::size_t rows : {0u, 1u, 82u, 512u}) {
            Bytes a(rows, std::vector<std::uint8_t>(cols));
            for (auto& row : a) for (auto& x : row) x = static_cast<std::uint8_t>(rng(2));
            auto m = packed(a, cols);
            std::size_t calls = 0;
            const auto rank = BinaryMatrix::rank_from_rows(rows, cols, [&] {
                require(calls < rows);
                return m.row_string(calls++);
            });
            require(rank == naive_rank(a, cols));
            require(calls == (cols ? rows : 0));
        }
    }
    const std::array<std::string_view, 5> input{"10", "01", "11", "00", "next"};
    std::size_t calls = 0;
    require(BinaryMatrix::rank_from_rows(4, 2, [&] { return input.at(calls++); }) == 2);
    require(input.at(calls) == "next");
#ifndef SKIP_RUNTIME_CHECKS
    rejected([] {
        int i = 0;
        BinaryMatrix::rank_from_rows(2, 1, [&] { return i++ == 0 ? "1" : "x"; });
    });
    BinaryMatrix checked(1, 17);
    for (std::size_t i = 0; i < 17; ++i) {
        std::string bits(17, '1');
        bits[i] = i % 2 ? '2' : static_cast<char>(0xff);
        rejected([&] { checked.set_row(0, bits); });
        require(checked.row_string(0) == std::string(17, '0'));
    }
    rejected([] { BinaryMatrix::rank_from_rows(1, 2, [] { return "1"; }); });
    rejected([] { BinaryMatrix::rank_from_rows(1, 2, [] { return "1X"; }); });
    rejected([] { BinaryMatrix::rank_from_rows(1, 65, [] { return "1"; }); });
#endif
}
int main(){small_exhaustive();random_cases();boundaries();row_strings();block_products();determinant_panels();block_elimination();streamed_rank();std::cout<<"binary matrix independent checks="<<checks<<'\n';}
