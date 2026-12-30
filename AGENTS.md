# Rules

- 保留 GAEA、Blender 和 GLB 原始資產。產出放在 Build，禁止直接修改 ThirdParty。
- 修改前讀本檔、CURRENT_TASK.md、RULES.md 和 ARCHITECTURE.md。交接檔只留本機，不納入 Git。
- Python 函式和類別欄位使用明確型別。地形變更後執行 python -B Tools/validate_serein.py，檢查接縫、植被、環線、橋位、峰高和路面淨空。
- 預設僅離線編譯。實機驗證需區分新舊版本的 Build/viewer.log 和 Build/log.txt。

# Architecture

本專案是 Windows C++ 瑞士山湖賽道預覽。build.cmd 透過 CMake 和相鄰的 Engine 建置，run.cmd 從 Build 執行 SereinViewer.exe。遊戲資產和參數留在此專案。

Tools/serein.py 生成閉合中心線、地形、調色表與霧粒子。Tools/refine.py 細分主網格，Tools/bake.py 的 backdrop 生成遠山，Tools/scatter.py 依三角形與道路淨空配置植被。新圖資料位於 Build/Serein，舊資料留在 Build/Lake271。

Game/Main.cpp 載入場景、相機和快捷鍵。Game/Circuit.h 將 Circuit.bin 的 6144 個 XYZ 公尺座標展開成路面、標線、橋梁和巡覽路線。Game/Terrain.h 設定天空、光照、湖面和粒子，Game/SurfacePolicy.hlsli 混合地表材質，Game/Vegetation.h 管理樹草。相鄰 Engine 提供 Wicked Engine、輸入、渲染生命週期與通用網格讀取。
Tools/serein.py 用獨立湖岸控制點生成地形，同時輸出 Houses.bin 與 Stones.bin。Game/Scenery.h 將木屋、石群和道路設施合併到同一個靜態網格。Tools/measure_vehicle.py 量測未載入場景的 V27 車輛靜態尺寸。
Tools/landscape.py 依實際地形取樣村落、碼頭、路肩與遠景植物，先產出 Village.bin 再由 scatter.py 避開建築。Tools/biome_atlas.py 將既有 CC0 貼圖和程序花葉打包成 Biome.png。Game/Vegetation.h 的 biome 依距離分區繪製，Game/Scenery.h 補上村莊及橋岸設施。
Tools/foliage.py 從 Assets/Serein 的 Poly Haven Fir Tree 01 裁取枝葉。Vegetation.h 合併 Forest.bin 與 Fir.bin，在 72 公尺分區切換遠景交叉片與近景共用樹木網格。兩者的亮度與明暗對比要一致，改其中一邊後用 forestcheck 比對 forest-detail 與 forest-distant。Scenery.h 依木板、灰泥、石板瓦和玻璃拆分建築材質。從 Build 執行 SereinViewer.exe dx12 alwaysactive review 會依序覆寫 lake、wide、village、grove、drive、chalet、cliff、approach、pass、turf 十張 JPG，記錄 viewer.log 並自動退出。
Game/Circuit.h 在柏油材質設定 userdata.x 為 0x41535048，讓 Game/SurfacePolicy.hlsli 用世界座標混合第二層磨耗，與地形材質旗標分開。Tools/serein.py 負責主稜及路旁屋址，Tools/bake.py 的 backdrop 生成外圍山脊。Game/Scenery.h 依 Village.bin 的位置及朝向生成旅館、教堂、農舍和木屋。
從 Build 執行 SereinViewer.exe dx12 alwaysactive roadside 可依巡覽方向檢查道路設施，擷取 bridge-lamps.jpg、turn-left.jpg 和 turn-right.jpg 後自動退出。
從 Build 執行 SereinViewer.exe dx12 alwaysactive forestcheck，在同一鏡位比較已載入分區的立體樹、遠景樹與正常切換，另拍駕駛視角，產生 forest-detail、forest-distant、forest-auto、forest-road 四張 JPG。遠景針葉林獨立材質共用 Biome.png。

Phase 3 將地形、道路和設施改由 Game/Sectors.h 分區，地形共用邊界頂點及法線，簡化網格鎖邊。道路中心線 20 公尺內的地形頂點在各級簡化中保持不變，避免遠景地形蓋住路面，因此 Circuit::load 要先於 Sectors::create。Tools/outcrops.py 與 Tools/habitat.py 在 Biome 後生成掃描模型、錨點、步道及林下植物。步道高度取自 Land.tri，不可用 AlpineLake.bin 的粗網格，否則路邊會浮空。Game/Crags.h 管理掃描模型的共用網格，Game/Districts.h 建立路旁設施和棚洞，Game/Lakeshore.h 管理水岸、石拱橋與纜車，Game/Boats.h 管理遊船和碼頭帆船。Tools/biome_atlas.py 另輸出 Conifers.png，遠樹使用兩個方向的樹冠圖。Tools/water.cmake 僅處理 Build 內的投影和水面著色器副本。

山體由 Tools/massif.py 生成：稜線往下的山脊與沖溝、侵蝕、少量斷續岩層、碎石坡。纜車與鐵路拱橋走廊必須保留原始高度，Tools/validate_scenery.py 會檢查塔腳和橋台是否著地。Tools/cliffs.py 在路旁 292 公尺內的陡坡外覆蓋塊狀岩殼（Cliffs.bin，Game/Cliffs.h）。Tools/rockface.py 烘出 Rock.png（俯視圖，只放平緩的大起伏）、Detail.bin 和 Blocks.png（可重複的稜角岩面）。著色器把 Blocks.png 從山壁側面投影，近處用 23 與 97 公尺，遠處用 97 與 410 公尺。Cliffs.bin 在 165 公尺換成較粗網格，交界的中點貼在粗網格邊上，不可用壓平的方式接合，會留下光滑帶。陡壁細節不可放進俯視圖或單一斜向投影，會被拉長，雜訊請用 SurfacePolicy.hlsli 的 RT_SIDE 或 massif.py 的 solid。

氛圍設定集中在 Assets/Sky/moods.txt，Game/Mood.h 和 Tools/daylight.py 讀同一份。daylight.py 烘出 Relief.png（沖溝、碎石、樹冠、天空可見度）、每種氛圍的 Sun 陰影圖和 Grade 調色表，太陽角度或 shade、grade 改了要重建。Tools/skies.py 會壓暗天空照片裡的太陽，避免重複打光。著色器從 sky.zenith 讀取濕度、雲影與夜晚強度。陰影只用三層，560 公尺外改讀烘好的 Sun 圖。

遠景森林分三級：174 公尺內立體樹，約 780 公尺內單棵交叉片，更遠用合併的樹團，地表同時畫成樹冠顏色。空氣霧用 moods.txt 的 fog 和 haze，不使用引擎的 Aerial Perspective。

近景草地由 Tools/meadow.py 與 Game/Meadow.h 負責。meadow.py 烘出地面高度和草、碎石的覆蓋範圍，Meadow.h 用整塊的草葉網格沿坡面鋪滿三圈（30、64、165 公尺），以升降草葉銜接，不用貼圖卡片。草葉要同時輸出正反兩面三角形，材質維持單面，引擎的雙面材質會翻轉法線，讓一半的草變暗。建築用地以 Vegetation.h 的 plots 矩形清空，樹木用較大的 sites 避讓。upscale 模式改用較少、較寬的草葉。

灌木與蕨類由 Tools/shrubs.py 成群配置，Tools/shrub_atlas.py 畫枝葉貼圖，Game/Shrubs.h 建網格。蕨類只種在樹蔭下。針葉與草的反射率在 SurfacePolicy.hlsli 隨距離降低（NEED、GRAS），否則逆光時整片枝葉會反光發白。螢幕空間接觸陰影已關閉，它需要的全畫面法線每幀約 3 ms。

Game/Scenery.h 的 Frame::panel 決定建築表面。大片木牆用 Cladding，單根木料用 Timber（紋理順著長邊），兩者共用 weathered_planks。Plain 只有頂點色與雜訊，不要用在木牆。

遊船沿橢圓航線等速前進，船身高度與傾斜讀引擎的 GetOceanPosAt。本地 +x 是船頭，+v 是左舷，朝向 (dx,dz) 的 yaw 為 atan2(-dz,dx)。船尾浪花和船波由 Tools/water.cmake 加進水面著色器，Boats.h 借用未使用的 rain_length、rain_speed、rain_scale、rain_splash_scale 傳船位、航向和轉彎率，日後要做下雨須先換傳遞方式。

run-performance.cmd 啟用 upscale，run.cmd 保留原生解析度。Game/Main.cpp 的 laptest、tourtest、survey 驗證方式見 README.md。Tools/lap_report.py 讀取整圈幀時間，Tools/validate_scenery.py 檢查場景錨點與路線距離。
