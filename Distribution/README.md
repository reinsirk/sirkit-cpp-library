# 配布

PRを `main` にマージすると、GitHub Actionsがマージ後のコミットから配布物を生成し、ZIPを照合してから公開します。リリース名とタグは、マージした日本時間の日付を `yyyymmdd` で表します。公開済みの日付タグは固定し、同じ日の後続分は次の日付のリリースに含まれます。[GitHub Releases](https://github.com/reinsirk/sirkit-cpp-library/releases)

リリースには全体版と、通常版・速度優先版それぞれの共通・GCC・Clang・MSVC版のZIPを添付します。各ZIPのSHA-256は `SHA256SUMS` で確認できます。

手元で同じ配布物を作るには、ライブラリのルートで次のコマンドを実行します。

```sh
python3 Scripts/package_release.py /tmp/sirkit-release
```

ソースは[通常版](../Readme.md)、[コンパイラ別版](../Variants/README.md)、[速度優先版](../Fast/README.md)を参照してください。オンライン判定は[現在版のVerify状況](../Verify/current/status.md)で管理します。
