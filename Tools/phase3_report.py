"""Assemble a local review page from archived viewer runs and game captures."""
from pathlib import Path

import numpy as np
from PIL import Image

from lap_report import read_lap


RUNS = [
    ("baseline1080","修改前原生","#71808c"),
    ("native1080","新版原生","#126c80"),
    ("performance1080","新版效能","#b24d1b"),
    ("tour","效能模式巡覽","#48671d"),
]
SHOTS = [
    ("道路與沿途設施", [
        ("bridge-lamps","跨湖橋"), ("pavement","柏油與護欄"), ("arrival","遊客中心"),
        ("terrace","湖畔咖啡座"), ("station","候車亭"), ("cut","擋土牆與防護網"),
        ("portal","棚洞入口"), ("gallery","棚洞照明"), ("exit","棚洞出口"),
        ("drive","北岸公路"), ("field","牧場與岩坡"), ("shops","店面與停車區"),
    ]),
    ("湖岸與山村", [
        ("wide","環湖全景"), ("marina","碼頭與帆船"), ("ferry","遊船與尾流"),
        ("arches","石拱鐵路橋與靜態列車"), ("lift","山坡纜車"), ("village","山村教堂"),
        ("cottages","林間旅館"), ("chalet","陽台與遮陽棚"), ("turf","庭院步道"),
        ("verge","路肩植被"), ("cliff","山壁近景"), ("lake","起始鏡位"),
    ]),
    ("對照檢查", [
        ("forest-detail","強制近樹"), ("forest-distant","強制遠樹"), ("forest-auto","正常切換"),
        ("turn-left","左彎"), ("turn-right","右彎"), ("forest-road","林道路段"),
        ("approach","接近林緣"), ("pass","通過林緣"), ("hamlet","西南岸路段"),
        ("wire","地形線框"), ("height","高度分布"), ("shore","橋邊視角"),
    ]),
]


def metrics(root: Path) -> str:
    rows,curves,legend,segments=[],[],[],[]
    for stem,name,color in RUNS:
        log=(root/f"{stem}.log").read_text(encoding="utf8")
        expected="1280x720" if stem in {"performance1080","tour"} else "1920x1080"
        if f"lap 1920x1080 internal {expected}" not in log or "lap complete" not in log:
            raise ValueError(f"Unexpected resolution or incomplete run in {stem}")
        d,ms=read_lap(root/f"{stem}.csv")
        rows.append(f'<tr><th><a href="{stem}.csv">{name}</a></th><td>{len(ms):,}</td>'
                    f'<td>{1000/ms.mean():.1f}</td><td>{np.percentile(ms,95):.2f}</td>'
                    f'<td>{np.percentile(ms,99):.2f}</td><td>{ms.max():.2f}</td>'
                    f'<td>{100*np.mean(ms<=1000/60):.2f}%</td></tr>')
        legend.append(f'<span style="color:{color}">━ {name}</span>')
        segments.append([1000/ms[(d>=i)&(d<i+1000)].mean() for i in range(0,9501,1000)])
        points=[]
        for m in range(0,9570,100):
            values=ms[(d>=m)&(d<m+100)]
            x=54+min(m+50,9570)*.096
            y=270-2*1000/values.mean()
            points.append(f"{x:.1f},{y:.1f}")
        curves.append(f'<polyline fill="none" stroke="{color}" stroke-width="2.8" points="{" ".join(points)}"/>')
    grid=[]
    for rate in [0,30,60,90,120]:
        y=270-rate*2
        col="#6b7c80" if rate==60 else "#d8dfde"
        grid.append(f'<path stroke="{col}" d="M54 {y}H975"/><text x="8" y="{y+5}">{rate}</text>')
    for km in range(10):
        grid.append(f'<text x="{54+96*km}" y="296">{km}</text>')
    per_km=''.join(f'<tr><th>{name}</th>'+''.join(f"<td>{x:.1f}</td>" for x in values)+'</tr>'
                   for (_,name,_),values in zip(RUNS,segments))
    labels="".join(f"<th>{k}–{k+1}</th>" for k in range(9))+"<th>9–9.57</th>"
    return f"""
    <h2>整圈表現</h2>
    <p>RTX 4060 Laptop GPU · DirectX 12 · 輸出 1920 × 1080。原生模式按輸出尺寸繪製，效能模式以 1280 × 720 繪製後升頻，減少陰影層數和近樹枝條。</p>
    <div class="overflow"><table><thead><tr><th>模式及原始檔</th><th>幀數</th><th>平均 FPS</th><th>P95 毫秒</th><th>P99 毫秒</th><th>最慢幀 毫秒</th><th>達 60 FPS 幀占比</th></tr></thead>
    <tbody>{''.join(rows)}</tbody></table></div>
    <p>前三組每幀前進 3 公尺，方便比較同一路線。最後一組以每秒 32 公尺連續巡覽。計時排除啟動與暖機。P95 代表有 95% 的幀在這個時間內完成，60 FPS 每幀的時間預算約為 16.67 毫秒。</p>
    <h2>沿線速度 <small>每 100 公尺平均 FPS</small></h2><div class="legend">{''.join(legend)}</div>
    <svg viewBox="0 0 1000 312" role="img" aria-label="依里程比較四組測試的平均幀率">{''.join(grid+curves)}<text x="946" y="296">km</text></svg>
    <details><summary>每公里平均 FPS</summary><div class="overflow"><table><tr><th>公里</th>{labels}</tr>{per_km}</table></div></details>
    """


def build(root: Path) -> None:
    gallery=[]
    for title,shots in SHOTS:
        gallery.append(f'<h2>{title}</h2><div class="grid">')
        for stem,caption in shots:
            with Image.open(root/f"{stem}.jpg") as shot:
                shot.verify()
            gallery.append(f'<a href="{stem}.jpg"><img loading="lazy" alt="{caption}" src="{stem}.jpg">{caption}</a>')
        gallery.append('</div>')
    page="""<!doctype html>
<html lang="zh-Hant"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Lac Serein · 環湖實測</title>
<style>
body{background:#f6f6f0;color:#193845;margin:auto;padding:4vw;max-width:1120px;font:16px/1.6 'Segoe UI','Microsoft JhengHei',sans-serif}
h1{font-size:clamp(40px,7vw,78px);letter-spacing:-.05em;margin:20px 0 0;line-height:1.1}
h2{border-top:1px solid #a7babb;padding-top:1em;margin-top:2em;font-size:1.45rem}
small{font-weight:400;color:#52646a;font-size:1rem}
p{max-width:85ch}
a,summary{color:#125e72;text-underline-offset:4px;cursor:pointer}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,306px),1fr));gap:20px}
img{display:block;width:100%;margin-bottom:.4em;border-radius:4px}
img:not(.map){aspect-ratio:1582/853;object-fit:cover}
.map{max-width:760px}
.overflow{overflow-x:auto}
table{width:100%;white-space:nowrap;border-collapse:collapse;font-variant-numeric:tabular-nums}
th,td{border-bottom:1px solid #ccd5d0;padding:.6em;text-align:right}
th:first-child{text-align:left}
.legend{display:flex;gap:1em;flex-wrap:wrap;font-weight:bold}
svg{width:100%;fill:#324852;font-size:17px}
</style>
<main><strong>SWISS ALPS　 /　 9.57 KM</strong>
<h1>Lac Serein</h1>
<p>瑞士山湖環線實測　·　<a href="#route">沿線地圖</a>　<a href="#gallery">實機畫面</a></p>
<a href="drive.jpg"><img src="drive.jpg" alt="北岸公路駕駛視角"></a>
""" + metrics(root) + """
<h2 id="route">環湖路線</h2>
<p>按 R 從南岸跨湖橋向東出發或暫停。以 32 公尺／秒巡覽，約 2 分鐘到達北岸棚洞，約 5 分鐘繞完一圈。這是攝影機巡覽，尚未加入車輛物理。</p>
<a href="Serein/Circuit.png"><img class="map" src="Serein/Circuit.png" alt="環湖路線與周邊設施"></a>
<div id="gallery">點選下方原生模式截圖可查看原始大小。截圖使用一般視窗，效能測試另以 1920 × 1080 輸出。</div>
""" + ''.join(gallery) + '</main></html>'
    (root/'Phase3.html').write_text(page,encoding="utf8")


if __name__ == "__main__":
    build(Path(__file__).resolve().parents[1]/"Build")
