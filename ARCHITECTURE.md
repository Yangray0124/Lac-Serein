# 湖區應用程式

F1 是獨立 CMake 消費端，透過 ENGINE_DIR 指向另一個 Git 工作目錄（預設 ../Engine）。runtime_app 建立 LakeViewer.exe，連結 Runtime::Runtime。第三方來源由引擎提供。舊 ThirdParty 目錄只保留本機備份，不再引用。

Game/Main.cpp 實作 runtime::View，決定相機初始值、場景、HUD、快捷鍵與驗證腳本。Game/Terrain.h 設定本場景的湖面、天空與陽光。引擎提供 Win32、輸入、攝影機、網格讀取及渲染生命週期。

Tools/bake.py 使用 Assets/Terrain/AlpineLake 的 GAEA 20250724/005 同版高度與底色，產生 ALP1。5 km 正方形，7686 對應湖面 0 m，24711 校準為最高峰 1000 m。水下深度依鄰域覆蓋率調整為約 0.4 至 4.4 m。CMake 監測原圖與轉換程式變更。

Phase 2 使用 Game/SurfacePolicy.hlsli 控制四層材質。Tools/bake.py 額外產生 12 km 遠景 Ridges.bin。F4 湖岸視角，Home 回到空中。
Phase 2.5 由 Tools/pack.py 打包兩張 RGBA 紋理。Game/SurfacePolicy.hlsli 控制世界座標細節尺度、湖岸濕度、色差和四層高度權重。
Phase 2.5.4 Tools/refine.py 以 SciPy 產生 Land.tri 作為主網格，ALP1 保留為基準與遠景。密度 1/2/6，交界共用頂點。遊戲開啟 HBAO、螢幕空間接觸陰影及四段方向光陰影。
Phase 2.5.5 Game/Terrain.h 設定天空、雲影、高度霧與光源。Game/Main.cpp 控制 ACES 與自動曝光，遠山共用主地形材質索引。SurfacePolicy 以世界座標、坡向與海拔模擬草地乾濕與岩層。
Phase 2.6 Tools/scatter.py 依 Land.tri 三角形面積與坡度散布 Fir.bin。Game/Vegetation.h 分區繪製並限制距離。樹的模型、貼圖與遠景圖來自 Tools/trees.py 和 Tools/boughs.py，風由 Game/Wind.hlsli 計算。Tools/water.cmake 只修改 Build 內的湖面像素著色器。
Phase 2.6.1 由 Game/Vegetation.h 在場景更新前調度。草地改由 Game/Meadow.h 繪製。Meadow.bin 為 MDW3、每邊格數、格距與最低高度，接著 4000² 個 uint16 高度（1/64 m）和 8000² 個 uint8 覆蓋值，127 以下是草，128 以上是碎石。樹木近景最多 3 × 3 個 96 m 區，移出後換回原網格。每層每幀最多建立一區。
2.6.2 近景樹改為 32 種固定局部網格實例，近景物件池按分區替換遠景樹群。遠山重用岩石與雪圖的顏色、高度通道。
Phase 2.7 Tools/foliage.py 自 Assets/Vegetation 製作近景松枝、草葉和樹皮的顏色與法線貼圖。近樹兩個材質分區，遠樹維持簡化模型。run.cmd 指向 LakeViewer27.exe。開場與 F8 固定在 (96, 50, -67)，Home 保留全景。
賽道規劃沿主湖岸環繞一圈，預留俯視圖下方陸地斷口作跨水橋位。後續先量測高程、坡度及橋台位置，尚未生成道路與橋梁。
2.7.1 Build/Lake271 存放獨立地形與植被資料，run.cmd 使用 LakeViewer271.exe。低坡限制平滑，草叢使用 32 種固定模型，30 m 內取最近 2048 叢。Tools/audit_slopes.py 檢查低坡局部高度差。
目前主線為 Lac Serein，流程見 AGENTS.md。新圖用 Tools/serein.py 與 Game/Circuit.h。舊版的地形、天空、map.glb、run-lake271.cmd 與 Build/Lake271 只留在本機，不納入 Git，建置也不需要。

## 比賽資料

Tools/race.py 讀 Circuit.bin 產生 Race.bin：uint32 中心點數與彎道數，float32 起跑里程、兩個分段里程、小地圖西緣、南緣與邊長，接著每個中心點的走線偏移、建議速度、曲率，最後是每個彎的起點、頂點、終點、方向、半徑、角度。同一支程式畫 Minimap.png 與 Boards.png，圖樣在 Boards.png 的位置要和 Game/Raceway.h 的座標一致。
Tools/car.py 產生 Car.bin（檔頭 CAR2，頂點色的不透明度是該點照得到的天光）與 Car_*.png，Car_print.png 是胎壁小字，Car_shade.dds 是車底的暗影。Game/Car.h 在載入時簡化成八級網格，六台車與幽靈車共用。Game/Bodywork.hlsli 畫車身表面，Tools/skyline.py 把賽道 96 處的四周景物存成 Skyline.png 供車身倒影，Game/Surround.hlsli 把倒影交給光照。Game/Blur.hlsli 是保護車子的動態模糊，Game/Focus.hlsli 讀出車子的位置。四者由 Tools/bodywork.cmake 放進 Build 內的著色器副本。
Game/Race.h 每幀以至少 240 Hz 的小步計算車輛，流程為選單、發車、比賽、結束。Build/records.bin 存計時賽最佳成績、分段、每 10 公尺的時間與幽靈車軌跡。
Tools/rails.py 讀 Circuit.bin 與 Meadow.bin 產生 Rails.bin，每個中心點兩個位元組，是左右護欄的高度（0 為沒有護欄，255 為全高）。
Game/Drive.h 的 Solids 是 0.25 公尺的俯視距離格，另存樹幹的圓。Track::rails 是高度從路面算起的障礙，Track::rest 從地面算起，兩者在橋上與隧道上方不同。Race::obstacles 在載入時把建築、岩石與樹填進去。Track::floors 是 0.5 公尺格的地板高度（觀景台、廣場、停車場），Track::stand 取地形與可開上去的地板中較高的一個。Machine::wild 表示車在地形上而不在路面上。
Tools/effects.py 產生 Skid.dds（胎痕不透明度，橫向為輪胎寬，縱向 2 公尺）、Flame.png（八格火焰，相加混合）與 Smoke.png。Game/Effects.h 的胎痕網格每片是獨立四邊形，28 個網格輪流覆寫，開局先沿走線在煞車區鋪舊胎痕。
Tools/transit.py 產生 Transit.bin（鐵路、橋墩、洞口、纜線與塔柱）和 Sites.bin（整平後的用地高度格）。

## 介面、旗子與聲音

Tools/hud.py 產生 Hud.png（圖集）、Keyboard.png、Gamepad.png 與 Hud.txt，每行是名稱、圖檔、x、y、寬、高。key. 是鍵帽，mini. 是放在文字旁、字較大的鍵帽，at. 與 pad. 是按鍵在鍵盤圖和手把圖上的位置。
Game/Pages.h 開啟時收走所有按鍵並暫停比賽。設定項目在 Game/Main.cpp 的 prepare 建立，每項有選項、讀取與寫入函式，Build/settings.txt 每行是名稱與選項編號。
Game/Flags.h 使用引擎的 streamout 頂點緩衝，Main::Render 在畫面繪製前上傳位置、法線與切線。
Build/Serein/Sound.bin 為 SND1、片段數，接著每段的名稱（12 位元組）、float32 基本音高、uint32 週期數、聲道數、影格數與 int16 取樣，44.1 kHz。引擎片段依音高遞增，基本音高是 V6 單側三缸，每兩轉三拍，Mixer::top 是遊戲轉速上限對應的音高。
Game/Film.h 以固定時間步長錄影：tick 收到 1/60 秒，引擎的遊戲速度設成 1/60 除以實際幀時間，因此水面、樹木、動態模糊與比賽一致。換鏡頭後先停住時間 60 幀（換天氣 110 幀）讓細節載入與光影收斂，這些幀不錄。畫面連同介面畫進另一張貼圖，兩幀後讀回並經管線送給 ffmpeg，最後與 film-sound.wav 合併。
film patch 對沒有點名的鏡頭只跑比賽與聲音、不畫面，每個實際畫面最多前進 40 格。film-cuts.txt 每行是鏡頭編號、在整片的起始格、在 film-patch.mp4 的起始格（沒拍為 -1）。film-shots.txt 的編號後可再接 14 個數字（起點、終點、at 兩組、視角、時鐘）試機位，不必重新編譯。Track::place 的側向以右側（山側）為正。
Tools/typeface.py 產生 Serein.ttf（直立）與 SereinSlant.ttf（微斜），只需要 Shapely，TrueType 表格自行寫出。Tools/hud.py 的鍵帽文字讀同一份字型，因此要先產生字型。

## 人物、道具、建築與夜間照明

Tools/figures.py 只在需要新人物時手動執行，從 MakeHuman 產生 Assets/People。Tools/models.py 是建置步驟，把 Assets/People 與 Assets/Props 簡化成四級，寫成 Build/Serein/Kit.bin 與 Kit/*.dds。Tools/slim.cpp 編成 slim.dll，供這兩支程式呼叫 meshoptimizer。Game/Kit.h 載入後以共用網格擺放，遠處自動換粗的一級。人物的衣服顏色由 SurfacePolicy.hlsli 的 PEOP 區塊染色，輕微晃動與歡呼由 Wind.hlsli 的第 6 類計算，90 公尺外停止。
Game/Carpentry.h 是建築用的幾何工具，Scenery 繼承它。Game/Sectors.h 的 thin 替村落分區做兩級較粗的網格。著色器的 GLAS 區塊畫窗戶、PLAS 區塊打散灰泥牆的重複污漬。
moods.txt 的 night 是房屋的燈，flood 是賽道的燈（0 到 1）。Lamps.bin 為 LMP1、列數、照射距離、外內錐角，接著每列是燈腳、燈頭、照射點、里程、離路中心距離、種類、燭光。Sun-*.png 紅色版是山影，綠、藍色版是遠處燈光。Game/Lighting.h 每幀調整燈的強度、挑兩盞最近的燈桿投影，並把光暈畫成面向鏡頭的四邊形。車燈由 Race::draw 控制，只有玩家的車燈投影。Tools/bodywork.cmake 另外修正引擎著色器 GetTextureIndex 的型別，讓車燈的光束圖案可用。
