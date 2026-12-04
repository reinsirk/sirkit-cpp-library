# 配布

GitHub Actionsは `main` が更新されると、更新後のコミットをマージ済みPRと照合します。一致したコミットから配布物を作り、ZIPを検査してから公開します。リリース名とタグは、マージした日本時間の日付を `yyyymmdd` で表します。公開済みの日付タグは固定し、同じ日の後続分は次のリリースに含まれます。[GitHub Releases](https://github.com/reinsirk/sirkit-cpp-library/releases)

リリースには全体版と、通常版・速度優先版それぞれの共通・GCC・Clang・MSVC版のZIPを添付します。各ZIPのSHA-256は `SHA256SUMS` で確認できます。

過去のマージ分を公開する場合は、Actionsの **Release** を `main` で手動実行し、そのPR番号を指定します。当時のマージコミットとマージ日を使います。

手元で同じ配布物を作るには、ライブラリのルートで次のコマンドを実行します。

```sh
python3 Scripts/package_release.py /tmp/sirkit-release
```

ソースは[通常版](../Readme.md)、[コンパイラ別版](../Variants/README.md)、[速度優先版](../Fast/README.md)を参照してください。オンライン判定は[現在版のVerify状況](../Verify/current/status.md)で管理します。
