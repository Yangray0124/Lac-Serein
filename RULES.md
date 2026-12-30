# 開發規範

- 修改前閱讀 ARCHITECTURE.md、RULES.md 與 CURRENT_TASK.md。CURRENT_TASK.md 僅供本機使用。
- 保留 GAEA、Blender 與 GLB 原始資產。轉換結果放在 Build。不要在 ThirdParty 直接改上游引擎。
- Python 函式使用完整型別註記，錯誤須明確回報。地形變更要驗證單位、湖面與最高點。
- 修改渲染後，檢查 Build/viewer.log、Build/log.txt 和引擎擷取的畫面。重新連結前先關閉舊執行檔。
