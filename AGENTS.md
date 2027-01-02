# Rules

- 保留 GAEA、Blender 和 GLB 原始資產。產出放在 Build，禁止直接修改 ThirdParty。
- 修改前讀本檔、CURRENT_TASK.md、RULES.md 和 ARCHITECTURE.md。交接檔只留本機，不納入 Git。
- Python 函式和類別欄位使用明確型別。地形變更後執行 python -B Tools/validate_serein.py，檢查接縫、植被、環線、橋位、峰高和路面淨空。
- 預設僅離線編譯。實機驗證需區分新舊版本的 Build/viewer.log 和 Build/log.txt。

# Architecture

本專案是 Windows C++ 瑞士山湖賽道，可自由參觀，也可開車比賽。build.cmd 透過 CMake 和相鄰的 Engine 建置，run.cmd 從 Build 執行 SereinViewer.exe。遊戲資產和參數留在此專案。

Tools/serein.py 生成閉合中心線、地形、調色表與霧粒子。Tools/refine.py 細分主網格，Tools/bake.py 的 backdrop 生成遠山，Tools/scatter.py 依三角形與道路淨空配置植被。新圖資料位於 Build/Serein，舊資料留在 Build/Lake271。

Game/Main.cpp 載入場景、相機和快捷鍵。Game/Circuit.h 將 Circuit.bin 的 6144 個 XYZ 公尺座標展開成路面、標線、橋梁和巡覽路線。Game/Terrain.h 設定天空、光照、湖面和粒子，Game/SurfacePolicy.hlsli 混合地表材質，Game/Vegetation.h 管理樹草。相鄰 Engine 提供 Wicked Engine、輸入、渲染生命週期與通用網格讀取。
Tools/serein.py 用獨立湖岸控制點生成地形，同時輸出 Houses.bin 與 Stones.bin。Game/Scenery.h 將木屋、石群和道路設施合併到同一個靜態網格。Tools/measure_vehicle.py 量測未載入場景的 V27 車輛靜態尺寸。
Tools/landscape.py 依實際地形取樣村落、碼頭、路肩與遠景植物，先產出 Village.bin 再由 scatter.py 避開建築。Game/Scenery.h 補上村莊及橋岸設施。
Vegetation.h 合併 Forest.bin、Orchard.bin 與 Fir.bin，以 72 公尺分區載入近景共用樹木網格，但每棵樹各自依高度與亂數在不同距離換成遠景交叉片。兩者的亮度與明暗對比要一致，改其中一邊後用 forestcheck 比對 forest-detail 與 forest-distant。Scenery.h 依木板、灰泥、石板瓦和玻璃拆分建築材質。從 Build 執行 SereinViewer.exe dx12 alwaysactive review 會依序覆寫 lake、wide、village、grove、drive、chalet、cliff、approach、pass、turf 十張 JPG，記錄 viewer.log 並自動退出。
Game/Circuit.h 在柏油材質設定 userdata.x 為 0x41535048，讓 Game/SurfacePolicy.hlsli 用世界座標混合第二層磨耗，與地形材質旗標分開。Tools/serein.py 負責主稜及路旁屋址，Tools/bake.py 的 backdrop 生成外圍山脊。Game/Scenery.h 依 Village.bin 的位置及朝向生成旅館、教堂、農舍和木屋。
從 Build 執行 SereinViewer.exe dx12 alwaysactive roadside 可依巡覽方向檢查道路設施，擷取 bridge-lamps.jpg、turn-left.jpg 和 turn-right.jpg 後自動退出。
從 Build 執行 SereinViewer.exe dx12 alwaysactive forestcheck，在同一鏡位比較已載入分區的立體樹、遠景樹與正常切換，另拍駕駛視角，產生 forest-detail、forest-distant、forest-auto、forest-road，以及逆光的 forest-back-detail、forest-back-distant 六張 JPG。

Phase 3 將地形、道路和設施改由 Game/Sectors.h 分區，地形共用邊界頂點及法線，簡化網格鎖邊。道路中心線 20 公尺內的地形頂點在各級簡化中保持不變，避免遠景地形蓋住路面，因此 Circuit::load 要先於 Sectors::create。Tools/outcrops.py 與 Tools/habitat.py 在 Biome 後生成掃描模型、錨點、步道及林下植物。步道高度取自 Land.tri，不可用 AlpineLake.bin 的粗網格，否則路邊會浮空。Game/Crags.h 管理掃描模型的共用網格，Game/Districts.h 建立路旁設施和棚洞，Game/Lakeshore.h 管理水岸，Game/Boats.h 管理遊船和碼頭帆船。Tools/water.cmake 僅處理 Build 內的投影和水面著色器副本。

山體由 Tools/massif.py 生成：稜線往下的山脊與沖溝、侵蝕、少量斷續岩層、碎石坡。纜車與鐵路拱橋走廊必須保留原始高度，Tools/validate_scenery.py 會檢查塔腳和橋台是否著地。Tools/cliffs.py 在路旁 292 公尺內的陡坡外覆蓋塊狀岩殼（Cliffs.bin，Game/Cliffs.h）。Tools/rockface.py 烘出 Rock.png（俯視圖，只放平緩的大起伏）、Detail.bin 和 Blocks.png（可重複的稜角岩面）。著色器把 Blocks.png 從山壁側面投影，近處用 23 與 97 公尺，遠處用 97 與 410 公尺。Cliffs.bin 在 165 公尺換成較粗網格，交界的中點貼在粗網格邊上，不可用壓平的方式接合，會留下光滑帶。陡壁細節不可放進俯視圖或單一斜向投影，會被拉長，雜訊請用 SurfacePolicy.hlsli 的 RT_SIDE 或 massif.py 的 solid。

氛圍設定集中在 Assets/Sky/moods.txt，Game/Mood.h 和 Tools/daylight.py 讀同一份。daylight.py 烘出 Relief.png（沖溝、碎石、樹冠、天空可見度）、每種氛圍的 Sun 陰影圖和 Grade 調色表，太陽角度或 shade、grade 改了要重建。Tools/skies.py 會壓暗天空照片裡的太陽，避免重複打光。著色器從 sky.zenith 讀取濕度、雲影與夜晚強度。陰影只用三層，560 公尺外改讀烘好的 Sun 圖。

遠景森林分三級：立體樹到 70–210 公尺（Tree::swap，越高的樹越遠），單棵交叉片到 611–870 公尺，更遠用合併的樹團，地表同時畫成樹冠顏色。兩處交接都由 Game/Wind.hlsli 的 rtTreeFade 逐棵淡出，新模型完全出現後舊的才開始消失。距離算法要和 Vegetation.h 的 reach 一致，swap 距離存在頂點色的不透明度。空氣霧用 moods.txt 的 fog 和 haze，不使用引擎的 Aerial Perspective。

樹有八種（雲杉、冷杉、落葉松、瑞士石松、歐洲赤松、樺、槭、山毛櫸），共 40 棵模型。Tools/boughs.py 畫枝條與樹皮貼圖，Tools/trees.py 建 Trees.bin 並從同一個模型烘出三個方向的遠景圖，改樹形要兩支都重跑。Vegetation.h 的 plant 依海拔與林分雜訊選樹種。Tools/foliage.py 從 Assets/Vegetation 與 Assets/Serein 裁出樹皮和枝葉，供 boughs.py 與 shrub_atlas.py 取用。貼圖一律用 Tools/cutout.py 寫成自帶縮圖的 DDS，不可交給引擎產生縮圖，它取四點中最不透明的一點，枝葉間的空隙會全部填滿，輪廓變成一團。

風在 Game/Wind.hlsli，由 Tools/wind.cmake 換掉 Build 內著色器的引擎風函式。陣風隨平均風速移動，樹幹與枝條是有阻尼的彈簧，擺動頻率依樹高計算。userdata.y 分辨 0 草與灌木、1 樹葉、2 遠景片、3 樹幹。第二組貼圖座標存柔軟度、相位與樹高，不可挪作他用。風速是 moods.txt 的 wind（公尺／秒）。從 Build 執行 SereinViewer.exe dx12 alwaysactive specimens 會拍八種樹的近照 specimen-0 至 7，以及晴天與風雨的連拍 wind-day、wind-storm 各 30 張。

近景草地由 Tools/meadow.py 與 Game/Meadow.h 負責。meadow.py 烘出地面高度和草、碎石的覆蓋範圍，Meadow.h 用整塊的草葉網格沿坡面鋪滿四級，到 330 公尺，不用貼圖卡片。每根草有 0 到 1 的排序，各自在不同距離升起或沉下，並隨距離變寬到約一個像素，所以沒有整圈的交界。排序與高度存在第二組貼圖座標，計算在 Wind.hlsli 的 rtPresence，必須和 Meadow.h 的 share 一致。改級距時前後兩級的進出距離要相同，數值取 1.5 公尺的倍數。碎石用同一套，大石頭最後消失。草葉用雙面材質、單份三角形，引擎會把背面法線翻下去，由 GRAS 區塊翻回來，少了這步一半的草會變暗。建築用地以 Vegetation.h 的 plots 矩形清空，樹木用較大的 sites 避讓。MEDIUM 與 LOW 改用較少、較寬的草葉。

灌木與蕨類由 Tools/shrubs.py 成群配置，Tools/shrub_atlas.py 畫枝葉貼圖，Game/Shrubs.h 建網格。蕨類只種在樹蔭下。針葉與草的反射率在 SurfacePolicy.hlsli 隨距離降低（NEED、GRAS），否則逆光時整片枝葉會反光發白。螢幕空間接觸陰影已關閉，它需要的全畫面法線每幀約 3 ms。

Game/Scenery.h 的 Frame::panel 決定建築表面。大片木牆用 Cladding，單根木料用 Timber（紋理順著長邊），兩者共用 weathered_planks。混凝土用 Concrete，貼圖寬 2.71 公尺，擋土牆與棚洞在 Districts.h 用 cast 依里程連續貼，雨痕與牆腳泥水由 SurfacePolicy.hlsli 的 CONC 區塊畫，淋不到雨的面（棚洞內牆）用 0.96 的頂點色標記，雨痕較淡。漆面、帆布、葉片、鋪面與步道分別用 Paint、Canvas、Leaf、Paving、Path，灰階紋理由 Tools/finishes.py 產生，顏色來自頂點色。金屬或漆面零件用 Circuit::coat。不要留下純色面。

遊船沿橢圓航線等速前進，船身高度與傾斜讀引擎的 GetOceanPosAt。本地 +x 是船頭，+v 是左舷，朝向 (dx,dz) 的 yaw 為 atan2(-dz,dx)。船尾浪花和船波由 Tools/water.cmake 加進水面著色器，Boats.h 借用未使用的 rain_length、rain_speed、rain_scale、rain_splash_scale 傳船位、航向和轉彎率，日後要做下雨須先換傳遞方式。

run-performance.cmd 以 MEDIUM 啟動（參數 medium，舊名 upscale 也通），run.cmd 依顯示卡自動選擇。Game/Main.cpp 的 laptest、tourtest、survey 驗證方式見 README.md。Tools/lap_report.py 讀取整圈幀時間，Tools/validate_scenery.py 檢查場景錨點與路線距離。

鐵路與纜車的路線、橋墩、隧道、車站用地都由 Tools/transit.py 決定，整地、植被避讓、檢查與畫面讀同一份（路線在 Transit.bin，整平後的用地高度在 Sites.bin）。Game/Transit.h 讀取並挖出洞口，Railway.h 建橋、隧道與行駛的列車，Cableway.h 建車站與循環纜車。要在路邊清出空地，加在 transit.py 的 pads、stops 或 stands，再重建並跑三支 validate。

兩個面共用同一平面會閃爍。改建築後從 Build 執行 SereinViewer.exe dx12 alwaysactive shots faces，再從專案根目錄執行 python -B Tools/overlaps.py，剩下的應只有手掌大小的接縫。看完刪除 Build/faces.bin。overlaps.py 和檢視器都很吃記憶體，不可同時執行。shots 讀 Build/shots.txt，每行是名稱、鏡頭與目標座標，輸出 shot-*.jpg。

比賽由下列檔案組成。Drive.h 是賽道座標、車輛物理、電腦車手與鍵盤轉向輔助，不依賴引擎，可單獨編譯測試。Car.h 載入車輛，Race.h 管理選單、流程、計時、鏡頭與畫面資訊，Raceway.h 建起跑門架、看台、路緣與廣告板。Tools/race.py 算出走線、建議速度、彎道表、小地圖與廣告板圖樣，Tools/car.py 從 V27-Twin.glb 抽出車輛，原檔不動。車子碰得到的東西由 Race::obstacles 從場景切出（車身高度 0.28 到 0.96 公尺），因此新設施要在它之前加入場景，名稱含 Raceway 或 Village sector。Race::walls 只量護欄位置，供看板與鏡頭使用。護欄開口由 Tools/rails.py 依地形決定，使用者要求不要限制車子開出賽道，不可在路旁加看不見的牆，也不要把開口封回去。離開路面後車子站在 Meadow.bin 的地面上（Machine::wild）。在路上的車只看路面高度的障礙，橋下的樑對路上的車不存在，這條判斷在 Machine::fence，改錯會讓整隊車卡在橋頭。發車與三座看台的位置同時寫在 Raceway.h 與 transit.py 的 STANDS，要一起改。
方向鍵放開後車子要停止轉向、朝當下的方向直走，不可自動把車頭轉回道路方向（Keyboard::steer）。輔助駕駛（ASSISTED）已依使用者要求移除，不可加回。Keyboard::steer 要在 Race::simulate 的每個物理步驟呼叫，不可每格畫面只算一次，否則幀數低時車子會左右擺。空白鍵是飄移（Machine::hand、drift），方向鍵決定角度，放開後車頭方向不變、車身滑到與車頭同向。飄移時入彎的抓地力依彎道需要調整（Machine::step 的 deep），改這段要讓離線程式按住兩鍵過完所有彎道，仍留在路上。改物理或路線後從 Build 執行 SereinViewer.exe dx12 alwaysactive racetest、racetest trial、racetest drift 和 racetest land，四者會自動開車、拍照、寫 viewer.log 後退出，成績另存測試檔並刪除，不會蓋掉 Build/records.bin。
畫面資訊在 Hud.h，Esc 頁面與設定在 Pages.h，兩者都用 Canvas.h 的 Brush 畫，單位是 1080 行高的畫面。圖樣（鍵帽、鍵盤、手把、圖示、柔邊）由 Tools/hud.py 產生。字型是自己畫的粗體，由 Tools/typeface.py 產生，44 以上的字用微斜版。字體已是粗體，bold 參數只做微調。不要加有邊界的底板，文字後面用 veil 的柔邊模糊。衝線前後的畫面要保持乾淨，名次表等車子通過鏡頭才出現。引擎會用 Esc 關閉程式，Pages.h 的視窗攔截要先收到按鍵。改介面後執行 SereinViewer.exe dx12 alwaysactive pages，它會自動按鍵、點選、拍照並從結束按鈕離開，自動測試不讀寫 Build/settings.txt。
胎痕、噴焰、輪胎煙、火花在 Effects.h，貼圖由 Tools/effects.py 產生。胎痕是環狀使用的 7168 片路面貼片，頂點與透明度在 upload 直接寫進引擎的緩衝區。使用者只要一點點動態模糊，快門長度在 Race::shutter，切換鏡頭與飄移時會縮短。
動態模糊不可碰到車子和它周圍的地面，這是使用者的要求。Game/Blur.hlsli 取代引擎的算法，離車 1.2 公尺內完全清楚，9 公尺外才全開。車子的位置與方向每幀由 Race::focus 寫進沒有使用的 rain_color，著色器一律用 Game/Focus.hlsli 的 rtFocus 讀。C++ 與著色器對這個欄位的位置差 4 個位元組，直接讀會錯位（曾因此讓保護範圍失效而沒人發現），所以只有三個數字可用，高度與方向合存在一個。日後要做下雨須先換傳遞方式。快轉的輪子在 Tools/bodywork.cmake 裡不把轉動算進動態向量，否則抗鋸齒會把胎邊抹糊。同一支程式也讓時間抗鋸齒丟掉上一幀被車擋住的路面顏色，否則車後會拖著尾燈的淡紅殘影，只在車子 12 公尺內、貼近路面處生效，放寬會讓草葉閃爍。改這段後要在著色器標色確認範圍，再跑 racetest drift，看 drift-fast、drift-in、drift-helmet 的車身和輪胎邊緣。
車身材質由 Game/Bodywork.hlsli 依車身座標畫：金屬漆、碳纖、接縫、螺絲、泥痕、排氣管燒色、胎壁字、煞車燈珠、煞車碟發光（Machine::heat）。材質的 userdata.x 是 0x43415200 加上 Tools/car.py 的 finish 編號，兩邊要一致，userdata.y 是賽道位置。車身借用 SHEENCOLORMAP 放 Skyline.png，胎面借用 SHEENROUGHNESSMAP 放 Car_print.png。貼字與條紋簡化時法線要用較嚴的限制（Pile::flat），否則會像布一樣起皺。接縫的位置避開車身文字，改塗裝要一起看。從 Build 執行 SereinViewer.exe dx12 alwaysactive racetest car 會拍停車近照 car-*.jpg。改著色器後第一次啟動要重新編譯，約多 2 分鐘。
車子底下的暗影是 Tools/car.py 從車身算出的 Car_shade.dds，由 Game/Car.h 貼在每台車下方，尺寸 SHADE 與 Car.h 的四邊形要一致，離地或在草裡會淡掉。路面的胎膠帶由 Circuit::wear 依走線、煞車與過彎力道算出，存在路面的第二組貼圖座標（離走線幾公尺、胎膠 0 到 1），標線與路緣磨損讀同一份。
旗子是 Cloth.h 的布料計算（不依賴引擎），由 Flags.h 掛到旗桿並每幀上傳頂點，420 公尺外停止計算。新旗子用 Flags::hoist，圖樣放在 Boards.png。
聲音全部來自 Assets/Audio 的錄音，來源寫在該處 README.md。引擎錄音是 CC BY 4.0，設定頁最下方的作者標示不可拿掉。Tools/sound.py 把引擎錄音的音高拉平後存成 Sound.bin，Mixer.h（不依賴引擎）依轉速混合播放。引擎片段要用數秒長的連續錄音，跳到別處時間隔 6 拍的倍數，短片段會聽出重複。Sound.h 送到音效卡。racetest 會把實際混音寫成 race-sound.wav，測試時喇叭不出聲。
使用者要求引擎與觀眾聲持續不斷，不可一陣一陣。Mixer.h 讓每段引擎錄音有 3 層、每種環境聲（風、輪胎、草地、觀眾）有 6 層同時播放，各層錯開起落，總音量不變，不可改回一段接一段。引擎各層能相加而不抵消，靠的是 sound.py 的 aligned 先把每個諧波的相位對齊，換錄音後要重跑。觀眾聲先由 even 拉平音量。每個聲音固定跟著同一台車（Race.h 的 ears），對手的音高各差幾個百分點（tune），否則相近的轉速會互相產生拍頻。
從 Build 執行 SereinViewer.exe dx12 alwaysactive film 會錄 Build/film.mp4（3 分 22 秒，1080p 60 格），加 draft 每秒只拍 10 格，用來看分鏡。分鏡表在 Game/Film.h 的 create。使用者要求比賽開始後不可突然切到沒有車的風景：純風景只放在開賽前，比賽中的風景與建築一律用 Pass（定點看車經過）或 Fly（空拍跟車），車隊要全程在畫面裡。只改幾個鏡頭時不必重錄，在 Build/film-shots.txt 每行寫一個鏡頭編號，執行 film patch，再執行 python -B Tools/film_join.py 接回去。每次比賽的過程完全相同，film-cars.txt 記錄每台車各時刻的位置，用來找機位。封面照用 film cover 拍，它讀 Build/cover.txt（比賽秒數、氛圍、鏡頭與目標相對車子的右、上、前公尺數、視角、列車時鐘），在同一場比賽裡逐張拍成 cover-01.png 起的無介面圖片，用 1.5 倍解析度算圖。每格固定是 1/60 秒，與電腦快慢無關，聲音由同一個混音器逐格產生。切到風景時引擎聲跟著車子並調小（Race::quiet），不會中斷。需要 PATH 上有 ffmpeg。film cover 也能拍楓葉山道（加 momiji），完整的 film 分鏡只有瑞士。

使用者反映過「太多模型都只是方塊貼一個材質」，新建的東西要有真實的形狀：厚度、倒角、開口、接合處。工具在 Game/Carpentry.h：wall 會挖出真的窗洞與門洞並做出牆厚，window、door、pane 裝進洞裡（雙開門用 leaf 與 gap，共用一根門楣），山牆三角部分的窗也由 wall 開洞，battens、logs、courses 做木牆、圓木牆與一片一片的屋瓦，rod、lathe、sweep 做圓的東西，box 會自動倒角。人和道具用現成模型：Frame::prop 放道具，guest 放坐著或站著的人，bistro 放餐桌椅，setDown 放到地面上。它們先記在 spots，由 Kit::place 一次放好，因此要在 Kit::place 之前呼叫。新增道具時把 Poly Haven 的 1K glTF 放進 Assets/Props 並在該處 README.md 補作者。
木屋平台、旅館露台等蓋住草地的地板要推進 Carpentry::floors，否則草會長穿。帳篷的位置同時寫在 Raceway.h 與 transit.py 的 TENTS，和看台一樣要一起改。
窗玻璃由 SurfacePolicy.hlsli 的 GLAS 區塊畫出室內、窗簾、貨架與山景倒影。頂點色的綠色存窗戶大小，15 格寬代表辦公室，全滿（1）保留給列車、纜車的深色車窗，不可混用。全景圖放在 SHEENROUGHNESSMAP，因為 SHEENCOLORMAP 已被 Relief.png 佔用。
夜間照明：Tools/lamps.py 決定燈桿位置並寫出 Lamps.bin，Game/Lighting.h 只把鏡頭 340 公尺內的燈做成真的光源，更遠的由 Tools/daylight.py 烘進 Sun-*.png 的綠、藍色版。FULL（16）與 260、340 公尺這三個數字在 lamps.py、Lighting.h 與 SurfacePolicy.hlsli 要一致。引擎的光強度上限是 65504，超過會溢位。夜間檢查用 racetest night。

效能用 racetest pace 量（Game/PaceTest.h，寫法見 README.md），瓶頸在顯示卡。使用者要幀率，但不接受畫面細節變少。比較前後版本時著色器也要是各自的版本，兩個執行檔共用 Build/shaders，曾因此把少畫了山壁貼圖的畫面當成原版，量出假的 70 FPS。暫時的測試開關不可留在使用者會玩的執行檔裡，也不可借用引擎預設不為 0 的欄位（weather.stars 預設 0.5）。會改變大小的文字用 Brush::text 的 grow 縮放，不可逐格改字級，引擎會每格重畫字形，一格多花約 20 ms。比賽用到的大字由 Hud::warm 先準備好。

發行用 python -B Tools/package.py，會把 Build 裡遊戲要讀的檔案包成 Build/LacSerein.zip（附 Play.cmd、C++ 執行檔元件、授權與作者）。先編譯並啟動過一次，讓編好的著色器一起放進去。新增遊戲要讀的資料夾時要加進 PARTS。包好後解壓到專案外的資料夾試跑，viewer.log 的 missing 要是 0。README 開頭的 GIF 在 Media，從 film.mp4 剪出，每張取同一個鏡頭內的 3 到 4 秒，單檔不超過 10 MB。

遠處的建築、車和石頭有簡化級別，平均省約 15% 的幀時間。建築與設施用 Sectors.h 的 pare：70、135、270、540 公尺各換一級，先去掉比半個像素窄的側面與小零件，圓的和大片的形狀交給簡化器，並把紋理座標列入限制，否則貼圖會滑動。道路在 Circuit.h 的 split 傳 true，維持舊的 thin，因為路面貼圖和胎膠一滑動就看得出來。百葉窗葉片後面有一片擋板（Scenery.h），遠處葉片拿掉時由它代替。擋板要離木牆壓條 7 公釐，貼在同一平面會閃爍。overlaps.py 對這 14 對仍會誤報，實際距離用 faces.bin 量過。Crags.h 先把重複的頂點接起來才能簡化，最近一級是原始掃描。Car.h 有 10 級。改級別後要跑 racetest pace stills，和前一版逐張比對，晴天、night、storm 都要看，並確認照片是 1920x1080。

畫質分 LOW、MEDIUM、HIGH，全部數值在 Game/Quality.h 的 shares。HIGH 就是遊戲原本的樣子，每一項都是 1 或 0，改動時不可讓它的畫面有任何不同，要和前一版的 racetest pace stills 逐張比對。自動選擇看顯示記憶體：7 GB 以上 HIGH，4.6 GB 以上 MEDIUM，其餘與內顯 LOW。測試一律用 HIGH，除非參數有 low 或 medium。弱顯示卡的瓶頸是三角形與物件數量，不是像素，省的時候先看這兩樣。
LOW 會去掉大網格最細的級別（Quality::trim），必須等 Race::obstacles 量完碰撞位置才能做，否則各畫質的碰撞會不同。模型的記憶體以 256 MB 為一塊、每個網格至少佔 64 KB，所以樹叢在 LOW 用 144 公尺分區。貼圖由 Quality::shrink 在處理器上壓縮後才送上顯示卡，交給引擎壓縮會留下約 450 MB 收不回來的空洞。LOW 的目標是總共不超過 1.7 GB（GTX 1050 只有 2 GB）。
Quality::mend 取消引擎的 CACHE_COHERENT_UMA 標記，否則內建顯示晶片建不出任何網格。引擎以 USE_FMADD=OFF 編譯（CMakeLists.txt），讓沒有 FMA3 的處理器（如 i7-3770）也能啟動。用 racetest pace low igpu 可以在內顯上測試，加 smallest 是自動縮到最小時的樣子。
LOW 與 MEDIUM 用引擎的 FSR 2 放大（Main.cpp 的 sharpen），它同時負責抗鋸齒，所以不再開 FXAA。貼圖的清晰度由 Quality::focus 依畫面大小補償，HIGH 完全不碰。LOW 從 720 行開始，Quality::fit 依幀數在 1080 到 400 行之間調整，太慢的大小不會再試，顯示記憶體不夠時不加大。在內顯上 720 行只比 540 行慢 18%，LOW 的瓶頸是三角形。
LOW 的第一層陰影只到 28 公尺（Mood.h）。引擎會把陰影往後推幾個陰影圖像素，範圍拉到 60 公尺時像素太粗，車子的影子會整個消失。路面在 LOW 也保留全部級別（Quality::roads），用簡化的路面，柏油顆粒會拉成條紋、裂縫會變形。這些網格不經過 trim，要在 Sectors.h 直接送上顯示卡，漏掉會整條路不見。

第二張地圖是日本楓葉山道（Momiji Pass，6.77 公里、25 彎），資料在 Build/Momiji，檔案格式與瑞士地圖相同。Game/Map.h 是地圖清單，讀檔一律用 Map::own（這張地圖自己的檔案）或 Map::any（自己沒有就用 Serein 的共用檔）。只屬於瑞士的湖、村落、鐵路、纜車用 Map::alps() 擋掉。換地圖是重新啟動程式（參數 momiji 或 serein），選擇存在 settings.txt 的 CIRCUIT，測試不加字就是瑞士。路寬 10 公尺，比瑞士每側窄 1 公尺（Track::slim），寫路寬相關的數字時要減掉它。
Tools/momiji.py 產生地形、路線、溪流與植物，再借用瑞士的工具（meadow、rails、lamps 等），用 momiji_sites.py 代替 transit.py，參數在 shared 裡覆寫。python -B Tools/momiji.py Build/Momiji all 依序跑完全部，約 4 分鐘。momiji_sites.py 的 LOTS 是 41 棟建築，起跑門架與看台的腳也在 places。momiji_trees.py 是八種秋天的樹，momiji_signs.py 是招牌與暖簾。瑞士的工具寫在 CMake 的 DEPENDS，修改後若沒有影響瑞士資料，要把檔案時間改回去，否則整張瑞士地圖會重建。
Game/Momiji.h 蓋溫泉街、旅館、湯屋、神社、茶屋、四座紅橋、電線桿、彎道鏡、溪流與落葉。從正面看建築時 +u 在左邊，貼字時左右容易相反。溪流的網格名稱是 Stream，不可改成會被當成地板或障礙的名稱。著色器用 rtAutumn 分辨這張地圖（Mood.h 在濕度上加 2），招牌是 PRIN、溪水是 STRM、落葉是 LEAF 區塊。
選單在車庫裡（Game/Hall.h），它是封閉的房間，地點在起跑線前 62 公尺的路面上方 1 公尺，只在選單開著時顯示，門固定關著，外面的東西一律不畫。使用者要求車庫、賽道圖、比賽是分開的畫面：按 START 後全螢幕顯示 Assets/Posters 的賽道圖（Race::leaving、rise、hold），再到起跑線，不可讓鏡頭從車庫飛出去。換地圖時 Game/Curtain.h 用獨立視窗蓋住螢幕，等新程式載入完才淡出，選單的選擇寫在參數 wish=模式,圈數,對手,車色,天氣（Race::wishes、obey），新程式直接開始比賽，不再停在選單。車庫的光不用天光：Hall::tell 在濕度上再加 4，Surround.hlsli 的 rtRoomRay 直接算出牆、燈帶與六角燈的倒影，Hall.h 改燈的位置時兩邊要一起改。車庫在時 rtFocus 是轉盤中心與門的方向，不是車子。測試與影片不進車庫（Race::staged），要看車庫用 racetest garage，要測換地圖用 racetest travel。車位 2 到 4 與畫面右側留給之後的連線房間。
楓葉山道的溪流由 Tools/momiji_sites.py 的 flow 決定：每 1.25 公尺一列，含水位、河寬、深槽位置、水深與急流程度，水位一路只降不升。源頭與橋上游的水位是 SOURCE、RUSH，橋下是路面減 DEPTH，村莊以下是 FALLS。整地時 relief 先在上游兩側留出山脊（divide），shape 再保證水面永遠低於兩岸，少了任何一個，遠處的河會浮在半空。改完用 Build/Check/river.py 檢查，「no bank」要是 0。Stream.bin 每列 52 個數字：位置、流向、坡度、半寬，再加橫向 15 點的水深、白沫與沿河位移。
溪水由 Game/Brook.hlsli 畫，是半透明材質：淺處看得到真正的河床，深處墨綠。波紋用第二組貼圖座標（沿河與離中線幾公尺），不可改用世界座標，河一轉彎會扭成漩渦。兩份波紋的週期必須處處相同，只有位移長度可以隨坡度變。水面對引擎是背面，法線要轉回朝上，否則會變成全反射的鏡子。溫泉池用同一個材質，水深填 -9。溪邊不用 Meadow 的碎石片，石頭放在 Stones.bin（上限 1 萬顆）。
楓葉山道的火山照富士山的照片做（momiji.py 的 volcano）：平頂火口、八個峰頭、上陡下緩、放射狀沖溝。高 998 公尺，只有瑞士地圖要求剛好 1000。樹線 500、雪線 520 以上，雪存在 Relief.png 的藍色版（樹線以上沒有樹冠，所以借用），0.5 是雪的邊緣，細長的雪舌由 SurfacePolicy.hlsli 的 capped 畫，改高度時兩邊的數字要一起改。VIEWS 列出迎面看得到火山的三段路，擋住視線的樹由 outlook 拿掉。
楓葉山道、車庫與車身的著色器只編進引擎的 TERRAINBLENDED 材質類型（SurfacePolicy.hlsli 開頭的 RT_GUEST，引擎原本的用途在 bodywork.cmake 關掉），由 Moods::separate 指定材質，瑞士地圖不必背這些程式，少了這步每幀多約 1 ms。只有這兩處用得到的新區塊要包在 RT_GUEST 裡。
地形與路面也有自己的著色器，同樣由 Moods::separate 指定：瑞士用 CARTOON，楓葉用 ANISOTROPIC，這兩個名稱在 bodywork.cmake 一開始就換成 RT_GROUND，引擎原本的用途不會啟用。SurfacePolicy.hlsli 裡地形與柏油的區塊包在 RT_LAND，其他東西的區塊包在 RT_THINGS，新區塊要放進正確的一邊，否則會整塊沒有效果。分開後瑞士每幀省約 0.7 ms、楓葉約 1.7 ms。把草和樹再分一類試過，沒有差別。
草地的遮擋查詢只在 LOW 關掉。HIGH 關掉反而每幀多約 0.4 ms。
車身不可低於地面：Machine::settle 依坡度先推算高度再平滑，少了這步，高速上坡時整台車會沉下約 17 公分。Machine::clearance 量車底六處與地面的距離，不夠時把車身或車頭抬起（heave、tilt），不影響抓地力與圈速。楓葉街道的石板由 Track::paved 依里程計算高度，數字和 Momiji.h 的 pavement 相同，範圍在 Map::street，要一起改。
楓葉山道邊坡的混凝土格框（法枠）在 Game/Cribs.h，照真實的舊格框照片做：稜角磨損的樑、略高的交叉塊、生鏽的岩栓，格子裡是草，或是泥土、落葉與蕨類。外觀由 SurfacePolicy.hlsli 的 CRIB 區塊畫，樑朝天的一面長青苔，朝下坡的一面是雨水的黑痕。頂點色的意思寫在 Cribs.h 開頭，紅色 0 是泥土，紅色 0 加綠色 1 是蕨類，紅色大於 .5 是沿路方向的樑。它有自己的四個遠近級別，不可改用 Sectors.h 的 pare，那裡會把 1.6 公尺的直樑整根去掉，60 公尺外只剩橫線。蕨類是真的葉片形狀，不可用 Shrubs.png 的貼圖，遠處會糊成一團。樹不種在樑上（Carpentry::barred）。
車子的影子要從輪胎底下開始。引擎會把所有物件往遠離光的方向推一段再畫進陰影圖（太陽在 HIGH 約 17 公分），光就從輪胎底部漏過去，看起來像浮空。Game/Sunward.hlsli 只把車子往光的方向移回來，車身被照亮時也移同樣的量，兩邊要一致，否則車身會長出雜影。車底暗影（Car.h 的 Shade below cars）是離地 5 公分的平面（要高過漆線與落葉），Bodywork.hlsli 最後一段改用它後面真正的路面位置去查圖，不可改回直接貼圖，否則從車後看會偏到輪胎外面。輪子比路面低 0.8 公分，當作被車重壓扁的部分。改動後用 racetest car（加 momiji）看 car-foot、car-step 與 foot-*。
輪胎帶起的東西在 Game/Debris.h：乾地揚塵、雨天水花、草地的泥土、飛散的草葉、石子與楓葉。粒子材質的標記是 DUST，bodywork.cmake 讓它只查一次陰影、靠近鏡頭時淡掉，否則每幀會多 2 ms 以上。使用者說過前車的揚塵太大，對手用 much=.5，不可調回。用 racetest dust 檢查，加 storm、night、momiji。
車尾的鬼影有兩個來源，都在 bodywork.cmake 的 temporalaaCS 段與 Focus.hlsli：車身邊緣的顏色混進旁邊的路面後跟著路面往後跑（rtOnCar），以及影子在路面上移動時留下舊影子（rtFresh）。改抗鋸齒後要放大 dust-chase 看輪胎旁的路面。
啟動畫面是封面 Assets/Posters/Cover.jpg（同一台車跨在兩張地圖上，不屬於任何一張），流程是封面 → 車庫 → START → 該賽道的圖 → 起跑線。賽道圖只在按 START 或換地圖時出現。Map::picture(Places) 是封面，Map.h、Canvas.h 的 posters、Hud::poster、Curtain::open 與 Quality.h 的略過清單都要認得它。封面由 Tools/cover.py 把兩張 film cover 照片沿斜線拼成，左右的車要剛好接起來：cover.txt 每行最後加上「列車時鐘 tied」，鏡頭會跟著車身傾斜，再從 cover-cars.txt 找轉向、俯仰、側傾都接近的兩個時刻。將來加第三張地圖時封面要改成三格。賽道圖由 Tools/poster.py 加字，鏡位寫在該檔開頭。照片不會跟著模型更新，改了圖裡看得到的東西（例如紅橋與護欄）就要重拍賽道圖與封面。
省顯示卡工作而畫面不變的三個檔案，都由 Main.cpp 的 Render 呼叫。Porter.h 在上一格還在畫時，用另一條複製佇列送物件資料，引擎就不必在每格開頭停下來等。同一檔案的 Lull：天空表只在天氣、太陽或天空改變後的 8 格重算。Shade.h 從太陽的方向看畫面範圍，影子不會落在畫面任何一點的物件就不畫進陰影圖，湖面倒影的範圍也算在內。改陰影距離或分層後要重新驗證。引擎沒有型別資訊，不可用 dynamic_cast。
這台筆電的顯示卡受 60 W 上限限制，時脈會隨負載下降，所以任何少做的計算都有用，包含另一條佇列上的工作，但省下的毫秒數會被降頻吃掉一部分。
著色器的程序雜訊（rtNoise）很貴，瑞士全部拿掉會少 1.4 ms。SurfacePolicy.hlsli 裡乘上 0 的雜訊要用 [branch] 跳過，新寫的圖樣也要這樣做。
引擎的工作執行緒偶爾會漏接最後一個工作，畫面會永遠停在載入，Main.cpp 每 30 格用空的工作叫醒它們。
載入時間寫在 viewer.log 的 pipeline ready 那行，每一段各花幾秒（Main.cpp 的 stage）。可以分開做的工作用 Quality.h 的 each 交給所有核心，各工作不可互相依賴，結果要依原本的順序寫回，否則碰撞與網格會每次不同。圖片由 Quality::Early 先讀，只在 HIGH 與 MEDIUM 有作用，車輛由 Car.h 的 prepare 在背景讀取與簡化。地形用 Sectors::read 讀，引擎的讀法會多上傳一次用不到的資料。實體要在主執行緒先建好，each 裡只填內容。
輪胎與影子之間的「縫」有兩個來源，都是煙塵。一是剛產生的煙塵出現在胎面下方（Debris.h 與 Effects.h 已改在輪胎後 2.04 到 2.08 公尺產生，Focus.hlsli 的 rtBeside 讓車底下不顯示煙塵）。二是 bodywork.cmake 省略極淡煙塵的門檻，必須用減的讓它從 0 開始，直接截斷會在車底暗處畫出一圈硬邊。
回放：Replay.h（不依賴引擎）每秒存 30 次、每台車 62 位元組，存在 Build/Replays，留最近 30 場加上按 K 保留的。Race.h 的 roll、expose、conclude、saved 負責錄，stage、ride、strike 負責播放。Watch.h 是播放畫面與影片輸出，Runs.h 是最近比賽的列表，Reel.h 是 Film.h 與 Watch.h 共用的取像，Cinema.h 用 Windows 內建的 Media Foundation 寫 MP4，不需要 ffmpeg。改車輛狀態的欄位時要提高 Replay 的版本號。改完從 Build 執行 racetest replay（可加 quick、trial、momiji）；racetest replay quick keep momiji 之後接 racetest tape serein，檢查從另一張地圖播放。測試用 Replays-test，不會碰到玩家的紀錄。
Sectors.h 的 pare 會保護兩種顏色相接的頂點，否則黑白格會被簡化成漸層和三角形（LOW 近看就看得到）。起跑線與發車格用標線的材質（Raceway.h 的 marks），不可改回 coat，它朝上的面有灰塵雜訊，黑格會像沒擦乾淨。
下載：Tools/install.ps1 從 GitHub 取最新版，安裝到 %LOCALAPPDATA%\Programs\LacSerein，再跑一次就是更新，設定、成績與回放會留下。Tools/package.py 自己從執行檔找出需要的 C++ 元件，v0.3 的壓縮檔少了 msvcp140_2.dll。多人連線的設計在 MULTIPLAYER.md，尚未實作。
楓葉山道的灰色護欄在紅橋前 0.3 公尺結束，收成往外彎的圓頭並有自己的立柱（Circuit.h 的 curl、apart）。橋的欄杆在 Momiji.h，改橋的起訖或欄杆柱的位置時兩邊要一起看，用 shots 拍四座橋的兩端檢查。
