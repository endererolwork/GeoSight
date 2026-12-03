# GeoSight — Çalışma Akışı

Bu doküman projeyi kurmak, geliştirmek, test etmek ve yayınlamak için kişisel çalışma rehberidir.
Tasarım için: [GDD.md](GDD.md).

---

## 1. Kurulum

1. **Visual Studio 2022** — Visual Studio Installer → *Game development with C++* iş yükü (MSVC v143, Windows 10/11 SDK).
2. **Unreal Engine 5.3** — bilgisayarda kurulu (5.3.2). İleride 5.5'e geçiş planlı.
3. **Cesium for Unreal v2.17.0** — Cesium yalnızca son 3 UE sürümünü desteklediği için Fab artık 5.3'e kurmuyor. 5.3 için son sürüm v2.17.0; resmi GitHub release'inden proje içine kurulur (aşağıda 5. adım, `Tools/Setup-Cesium.ps1`). `Plugins/CesiumForUnreal/` git-ignored, her klonda script ile indirilir.
   - 5.5'e geçerken: `.uproject` → `EngineAssociation` = 5.5, `Plugins/CesiumForUnreal` klasörünü sil, script'i `-Version 2.28.0 -EngineTag 55` ile çalıştır (veya Fab'dan motora kur ve klasörü sil).
4. **Git + Git LFS**
   ```powershell
   git lfs install
   ```
5. **Repoyu klonla ve hook'u aç**
   ```powershell
   git clone https://github.com/endererolwork/GeoSight.git
   cd GeoSight
   git config core.hooksPath Tools/hooks
   powershell -ExecutionPolicy Bypass -File Tools/Setup-Cesium.ps1   # Cesium v2.17.0 (UE 5.3), ~1 GB
   ```
6. `GeoSight.uproject` → sağ tık → *Generate Visual Studio project files* → `GeoSight.sln` → **Development Editor | Win64** → Build.
7. Editörde **Cesium** paneli → *Connect to Cesium ion* → tarayıcıda giriş.

### İlk level (M1) — script ile
Level `Tools/Editor/create_elmadag_level.py` ile kod üzerinden kurulur (tekrar çalıştırılabilir, level'ı sıfırdan oluşturur):
1. Editörde Cesium ion'a giriş yapılmış olmalı (token git-ignored asset'te kalır, level'a yazılmaz).
2. **File → Execute Python Script...** → `Tools/Editor/create_elmadag_level.py`.
3. Script `/Game/Maps/L_Elmadag`'i oluşturur: `CesiumGeoreference` (origin 39.8167 / 33.0061 / 2000 m), Cesium World Terrain (ion 1) + Bing Maps Aerial (ion 2), `CesiumSunSky`, `GeoAnchoredMarker` (zemine oturan camgöbeği kule) ve kulenin 1,4 km batısında, zeminden 900 m yukarıda, kuleye bakan `PlayerStart`.
4. **Play** → terrain yüklenince karşılaştırma kendiliğinden çalışır. Tuşlar aşağıda.
`Config/DefaultEngine.ini` editör ve oyun varsayılan haritası olarak `L_Elmadag`'i kullanır.

Editörü açmadan (headless) da kurulabilir; editör kapalı olmalı:
```powershell
& "C:\Program Files\Epic Games\UE_5.3\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\GeoSight.uproject" -ExecutePythonScript="$PWD\Tools\Editor\build_level_headless.py" -unattended -nullrhi -nosplash -nopause
```
Level'da şu aktörler hazır gelir; terrain karoları yüklendikten sonra butona bas:
- `VisibilityHeatmap_Elmadag`: **Compute Heatmap**
- `ObserverPlacementPlanner_Elmadag`: **Optimise Observers**
- `RoutePlanner_Elmadag`: **Plan Route**
- `ScenarioComparer_Elmadag`: **Compare Scenarios**, **Show A / B / Difference**, *Live Update*

### Play modunda what-if (M6)
**Araç neyi anlatıyor?** "Bu araziyi kuleler ne kadar görüyor ve en az görünen yol hangisi?" **A** bugünkü kuleler, **B** senin önerin (A'nın kopyası olarak başlar). B'ye kule ekleyip çıkarınca kapsama ve rota nasıl değişiyor, onu gösterir.

**Play** → solda kontrol paneli, sağda rehber açılır (H veya F1 ile gizlenir).

| Tuş | İş |
|---|---|
| Sol tık | B'ye, tam tıkladığın noktaya kule koy (düzenleme modu) |
| Sağ tık | 100 m içindeki en yakın kuleyi B'den çıkar (düzenleme modu) |
| Tab | Düzenleme modu (imleç) ↔ bakış modu (fare kamerayı çevirir) |
| W A S D / oklar | Uç (36 m/s); **Shift** basılıyken 5 kat hızlı |
| E / Q (veya Space / Ctrl) | Yüksel / alçal |
| 1 / 2 / 3 | A haritası / B haritası / A'dan B'ye fark haritası |
| C | Yeniden karşılaştır (başlangıçta ve her düzenlemeden sonra kendiliğinden çalışır) |
| R | B'yi A'nın kulelerine döndür |
| H veya F1 | Rehberi gizle / göster |
| Esc | Play'i durdur (editörde) |

| Renk | Anlamı |
|---|---|
| Sarı | A/B haritası: neredeyse kesin görülür |
| Yeşil-turkuaz | A/B haritası: yaklaşık yarı yarıya görülür |
| Koyu mor | A/B haritası: gizli (sırtın arkasında veya çok uzak) |
| Kırmızı alan | Fark haritası: B burayı A'dan daha çok görüyor |
| Mavi alan | Fark haritası: B burayı daha az görüyor (renksiz: değişiklik yok) |
| Camgöbeği | A'nın kulesi; geniş çizgi: A için en az görünen rota |
| Macenta | B'ye eklediğin kule; dar çizgi: B için en az görünen rota |
| İnce beyaz çerçeve | Analiz edilen 2 × 2 km alan |
| Turuncu kule | Editörde *Optimise Observers*'ın seçtiği yer |
| Beyaz / kırmızı çizgi | Editörde *Plan Route*: en az görünen rota / en kısa yol |

| Terim | Anlamı |
|---|---|
| Coverage (kapsama) | Alanın tamamında ortalama görülme olasılığı; kuleler için yüksek olan iyi |
| Route length | Alanı en az görünerek (ve dik yamaçlardan kaçınarak) geçen yolun uzunluğu |
| Route in sight | O yolun, kulelerin görmesi beklenen metresi |
| Detection range | Açıktaki bir hedefin yarı yarıya fark edildiği mesafe |
| Route avoids being seen | 0 = en kısa yol; büyüdükçe gizli kalmak için daha uzun dolaşır |

- **Kule tepeye mi konuyor?** Elle tıklayınca tam tıkladığın noktaya konur; çukura koyarsan az görür. Tepeleri kendisi seçen araç *Optimise Observers*.
- Kulenin gözü zeminden 10 m yukarıda. Model uzaktan bulunabilsin diye 6 kat büyük çizilir; hesap gerçek yüksekliği kullanır.
- Slider'lar bırakınca uygulanır. Sadece değişen gözcüler yeniden hesaplanır.
- Konsoldan (`~`) aynı işlemler: `GeoSightPlaceTower X Y`, `GeoSightRemoveTower X Y` (ekran oranı: 0 0 sol üst, 1 1 sağ alt).

Elle kurmak istersen: Cesium paneli → *Quick Add* → Cesium World Terrain + Bing Maps Aerial, Cesium SunSky; georeference origin'i yukarıdaki değerlere ayarla; Place Actors'tan *Geo Anchored Marker* sürükle.

Not: Water eklentisi `.uproject`'te kapalı (projede su yok). Açıksa editör "Missing Project Settings / Water Body Collision profile" uyarısı verir.

### Sorun giderme: `BinaryFormatter ... have been removed`
UE 5.3'ün UnrealBuildTool'u .NET 6 ister. `Build.bat`, PATH'in başına motorun kendi .NET 6'sını ekler; PATH'te `<` `>` `&` `|` gibi cmd özel karakterleri içeren bir girdi varsa (ör. kopyala-yapıştırdan kalmış `C:\Users\<YourUsername>\npm-global`) bu satır bozulur, sistemdeki .NET 10 devreye girer ve derleme makefile aşamasında bu hatayla çöker.
- Kalıcı çözüm: *Sistem → Ortam Değişkenleri → Kullanıcı Path* içinden hatalı girdiyi silip doğru yolla değiştir, VS/terminali yeniden aç.
- Geçici çözüm: UBT'yi doğrudan motorun .NET 6'sıyla çalıştır:
  ```powershell
  $d = "C:\Program Files\Epic Games\UE_5.3\Engine\Binaries\ThirdParty\DotNet\6.0.302\windows"
  $env:PATH = "$d;$env:PATH"; $env:DOTNET_ROOT = $d; $env:DOTNET_MULTILEVEL_LOOKUP = "0"
  Push-Location "C:\Program Files\Epic Games\UE_5.3\Engine\Source"
  dotnet ..\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll GeoSightEditor Win64 Development "-Project=$((Resolve-Path ~\Desktop\EtiqaProjects\GeoSight\GeoSight.uproject))" -WaitMutex
  Pop-Location
  ```

---

## 2. Klasör yapısı

```text
GeoSight/
├─ GeoSight.uproject          # CesiumForUnreal eklentisi açık
├─ Config/                    # Default*.ini (token YOK)
├─ Content/                   # .uasset/.umap → Git LFS
│  └─ CesiumSettings/CesiumIonServers/   # token burada → .gitignore
├─ Source/
│  ├─ GeoSight.Target.cs / GeoSightEditor.Target.cs
│  └─ GeoSight/
│     ├─ GeoSight.Build.cs    # Core, CoreUObject, Engine, CesiumRuntime
│     ├─ Public/Geo/GeoAnchoredMarker.h
│     └─ Private/Geo/GeoAnchoredMarker.cpp
│  (M2+) GeoSightCore/        # UObject'siz saf C++ çekirdek
│  (M2+) GeoSightTests/       # Automation testleri
├─ Plugins/CesiumForUnreal/   # Setup-Cesium.ps1 ile indirilir → .gitignore
├─ Tools/hooks/               # pre-commit (token kontrolü) + Git LFS hook'ları
├─ Tools/Setup-Cesium.ps1     # Cesium v2.17.0 (UE 5.3) indirme script'i
├─ Docs/media/                # README ekran görüntüleri (LFS)
├─ GDD.md  README.md  WORKFLOW.md
```

---

## 3. 4 haftalık plan (günde 2–3 saat)

| Hafta | Gün | İş | Milestone |
|---|---|---|---|
| **1** | 1 | Kurulum, proje, repo, dokümanlar, `AGeoAnchoredMarker` | M1 |
| | 2 | Level: georeference, terrain, imagery, SunSky; marker'ı doğrula | M1 |
| | 3 | `GeoSightCore` modülü, `ILineOfSightQuery`, analitik heightfield sahtesi | M2 |
| | 4 | `FWorldLineOfSightQuery` (Cesium tile collision), debug draw | M2 |
| | 5 | LOS Automation testleri, tile LOD/yüklenme sorunları | M2 |
| **2** | 6 | AOI grid, `ICellSampler` (jitter), `IDetectionModel` (lojistik Pd) | M3 |
| | 7 | `FMonteCarloVisibility`, seed'li `FRandomStream`, standart hata | M3 |
| | 8 | Async hesaplama (`ParallelFor` / `UE::Tasks`) | M3 |
| | 9 | Heatmap overlay (dinamik texture + decal/material), lejant | M3 |
| | 10 | Yakınsama testleri, ilk Insights ölçümü | M3 |
| **3** | 11 | Aday nokta üretimi (sırtlar/tepeler), kapsama matrisi | M4 |
| | 12 | Lazy greedy optimizer + brute force karşılaştırma testi | M4 |
| | 13 | Maliyet grid'i (görünürlük + eğim), `FAStarRouter` | M5 |
| | 14 | Rota çizimi, maruziyet profili, A* testleri | M5 |
| | 15 | Tampon / hata düzeltme | M4–M5 |
| **4** | 16 | UMG paneli: gözcü ekle/sil/sürükle, slider'lar | M6 |
| | 17 | Senaryo karşılaştırma (A/B), incremental yeniden hesap | M6 |
| | 18 | Unreal Insights profil, darboğaz optimizasyonu | M7 |
| | 19 | Test paketini tamamla, performans tablosunu doldur | M7 |
| | 20 | GIF kaydı, README cilası, v1.0 tag | M7 |

---

## 4. Kullanılan Unreal / Cesium API'leri (Unity karşılıklarıyla)

| Unreal / Cesium | Ne işe yarar | Unity karşılığı |
|---|---|---|
| `AActor` | Sahnedeki nesne | `GameObject` + `MonoBehaviour` |
| `UActorComponent` / `USceneComponent` | Davranış / transform bileşeni | `Component` / `Transform` |
| `UStaticMeshComponent` | Mesh çizimi | `MeshFilter` + `MeshRenderer` |
| `UPROPERTY(EditAnywhere)` | Inspector'da düzenlenebilir alan | `[SerializeField]` |
| `UFUNCTION(BlueprintCallable)` | Blueprint'ten çağrılabilir fonksiyon | `public` metot / UnityEvent |
| `BeginPlay()` | Oyun başlarken | `Start()` |
| `Tick()` | Her kare | `Update()` |
| `OnConstruction()` | Editörde yerleştirme/değişimde | `OnValidate()` (+ `[ExecuteAlways]`) |
| `PostEditChangeProperty()` | Inspector'da alan değişince | `OnValidate()` |
| `CreateDefaultSubobject<T>()` | Constructor'da bileşen oluştur | `AddComponent<T>()` / prefab |
| `ConstructorHelpers::FObjectFinder` | Asset referansı | `Resources.Load` / serialized ref |
| `UWorld::LineTraceSingleByChannel` | Işın testi | `Physics.Raycast` |
| `ParallelFor`, `UE::Tasks` | Paralel iş | `Parallel.For`, Job System |
| `FRandomStream` | Seed'li rastgele | `System.Random(seed)` / `Unity.Mathematics.Random` |
| `UE_LOG` | Log | `Debug.Log` |
| `ACesiumGeoreference` | Dünya orijinini lat/lon'a bağlar | `CesiumGeoreference` (Cesium for Unity) |
| `UCesiumGlobeAnchorComponent` | Aktörü lat/lon/yükseklikte sabitler | `CesiumGlobeAnchor` |
| `ACesium3DTileset` | Terrain / 3D Tiles akışı | `Cesium3DTileset` |
| `UCesiumIonRasterOverlay` | Uydu görüntüsü katmanı | `CesiumIonRasterOverlay` |
| `ACesiumSunSky` | Konuma göre güneş/atmosfer | `CesiumSunSky` (Unity'de manuel ışık) |
| Automation Spec (`BEGIN_DEFINE_SPEC`) | Birim/entegrasyon testi | Unity Test Framework (NUnit) |
| Unreal Insights | Profilleme | Unity Profiler |

---

## 5. Test ve profilleme

### Automation testleri (M2'den itibaren)
- Testler `GeoSightTests` modülünde, isim önekiyle: `GeoSight.Core.Visibility.*`, `GeoSight.Core.Placement.*`, `GeoSight.Core.Routing.*`.
- Çekirdek algoritmalar sahte `ILineOfSightQuery` (analitik tepe/vadi) ile test edilir; dünya veya Cesium gerekmez.
- Editörden: *Tools → Session Frontend → Automation* → `GeoSight` filtrele → Start.
- Komut satırından:
  ```powershell
  & "C:\Program Files\Epic Games\UE_5.3\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\GeoSight.uproject" -ExecCmds="Automation RunTests GeoSight; Quit" -unattended -nopause -nullrhi -log
  ```

### Unreal Insights
1. Editörü `-trace=cpu,gpu,frame,bookmark,task` ile başlat (veya konsolda `Trace.Start cpu,frame,task`).
2. Hesaplamaları `TRACE_CPUPROFILER_EVENT_SCOPE(GeoSight_MonteCarlo)` gibi scope'larla işaretle.
3. `Engine\Binaries\Win64\UnrealInsights.exe` → son trace'i aç → Timing Insights.
4. Sonuçları README'deki performans tablosuna yaz (donanım bilgisiyle).
5. Başsız (UI'sız) dışa aktarma: `UnrealInsights.exe -OpenTraceFile=<trace> -NoUI -AutoQuit -ExecOnAnalysisCompleteCmd="TimingInsights.ExportTimerStatistics C:/tam/yol/timers.csv -threads=*"`. CSV yolunda boşluk olmasın (iç içe tırnak çalışmıyor). Benchmark çıktısı: `Docs/profiling/perf_benchmarks_timers.csv`.

### Canlı Cesium ölçümü + README görselleri (M7)
```powershell
& "C:\Program Files\Epic Games\UE_5.3\Engine\Binaries\Win64\UnrealEditor.exe" "$PWD\GeoSight.uproject" -ExecutePythonScript="$PWD/Tools/Editor/capture_showcase.py" -unattended -nosplash -nopause
```
Editör penceresi açılır, terrain yüklenince dört butona sırayla basar, `Saved/Showcase/results.json` ve dört ekran görüntüsü yazar, ~1 dakikada kapanır. Pencere şart: `-nullrhi` / `-RenderOffscreen` ile Cesium karo seçmez. Görselleri JPEG'e çevirip `Docs/media/`'ya koy.

### Hızlı kontroller
- `stat unit`, `stat fps`, `stat game` — kare süresi.
- `ShowFlag.Collision 1` — Cesium tile collision'ı görmek için.

---

## 6. Kod kuralları (C++ / OOP / SOLID)

- **Blueprint'te mantık yok.** Tüm davranış C++'ta; editör sadece aktör yerleştirmek ve Details panelinden veri düzenlemek için. Sınıflar varsayılan olarak `NotBlueprintable`, `BlueprintCallable` yalnızca M6 UI'si gerçekten isterse.
- **SRP:** Her sınıf tek iş yapar (ör. `AGeoAnchoredMarker` sadece konumlandırır; görünürlük hesabı başka sınıfta).
- **OCP / DIP:** Değişen kısımlar arayüz arkasında (`ILineOfSightQuery`, `ICellSampler`, `IDetectionModel`, `IObserverPlacementStrategy`); algoritmalar somut sınıfa değil arayüze bağımlı, bağımlılıklar constructor'dan verilir.
- **LSP / ISP:** Arayüzler küçük ve tek amaçlı; sahte (test) implementasyonlar gerçeğinin yerine sorunsuz geçer.
- **Değer tipleri:** Alan verisi `GeoSight::Geo::FGeodeticPosition` gibi immutable, UObject'siz sınıflarda; oluşturulurken doğrulanır.
- Unreal isimlendirmesi: `A`/`U`/`F`/`I` önekleri, `GeoSight::` namespace'i, `Public/` (API) – `Private/` (uygulama) ayrımı.

## 7. Git kuralları

- Ana dal: `main`. İş dalları: `feature/m2-los-service`, `fix/heatmap-seams`.
- **Conventional Commits**: `feat(m2): add terrain line-trace visibility query`, `fix:`, `test:`, `docs:`, `perf:`, `refactor:`, `chore:`.
- Her milestone sonunda tag: `v0.1-m1`, `v0.2-m2` …
- Binary dosyalar LFS'te (`.gitattributes`). Kontrol: `git lfs ls-files`.
- Commit öncesi: `git status` ile `Saved/`, `Intermediate/` gibi klasörlerin girmediğini kontrol et.

### Cesium ion token
Repo **public** olduğu için token asla commit edilmez.

- Cesium for Unreal 2.x token'ı `Content/CesiumSettings/CesiumIonServers/` altındaki asset'te tutar. Bu klasör `.gitignore`'da; Cesium paneline giriş yapınca yeniden oluşur.
- `Config/DefaultGame.ini` içinde `CesiumRuntimeSettings` bölümüne token değeri **yazılmaz**.
- `Tools/hooks/pre-commit` her commit'te staged dosyaları tarar ve şunları reddeder:
  - JWT biçimli dizgiler (`eyJ…` ile başlayan üç parçalı token),
  - değeri dolu bir `DefaultIonAccessToken` satırı,
  - `Content/CesiumSettings/CesiumIonServers/` altındaki dosyalar.
  LFS dosyalarında pointer yerine diskteki gerçek dosya taranır.
- Kurulum (her klonda bir kez):
  ```powershell
  git config core.hooksPath Tools/hooks
  ```
  (Git LFS hook'ları da `Tools/hooks` içinde, yani LFS bozulmaz.)
- `--no-verify` kullanma. Token sızarsa: https://ion.cesium.com/tokens → revoke → yeni token.

---

## 8. CV satırı

> **GeoSight** — UE5 C++ ve Cesium for Unreal ile gerçek Ankara arazisinde gözetleme noktası yerleşimi ve en az görünür rota için Monte Carlo görüş hattı (line-of-sight) karar destek aracı; lazy-greedy yerleşim optimizasyonu, görünürlük maliyetli A*, Automation testleri ve Unreal Insights profillemesi. *(github.com/endererolwork/GeoSight)*

## 9. Mülakat konuşma noktaları

1. **Neden Monte Carlo?** Tek ışın ya görür ya görmez; gerçekte sensör konumu, göz yüksekliği ve DEM çözünürlüğü belirsiz. Hücre başına örnekleyip olasılık + standart hata vermek kararın ne kadar güvenilir olduğunu gösteriyor; seed'li olduğu için tekrarlanabilir ve test edilebilir.
2. **Yerleşim optimizasyonu:** "En az bir gözcünün görme olasılığı" amaç fonksiyonu submodular; bu yüzden greedy (1 − 1/e) garantisi veriyor. Lazy evaluation ile maliyet ciddi düşüyor; küçük örneklerde brute force ile doğruladım.
3. **Mimari:** Algoritmalar UObject'siz saf C++ çekirdekte, Unreal tarafı ince adaptörler. `ILineOfSightQuery`, `ICellSampler`, `IDetectionModel` arayüzleri sayesinde testte analitik arazi, uygulamada Cesium terrain kullanılıyor (Dependency Inversion, Open/Closed).
4. **Performans ve büyük dünya:** Hücre × gözcü × örnek patlaması → çekirdekte `ParallelFor` (analitik arazide ~12 kat hızlanma), gözcü başına satır önbelleği, lazy greedy; Insights ile ölçtüm. Canlı Cesium arazisinde ışınlar ana thread'de, çünkü Cesium collider'ları akış sırasında ekleyip çıkarıyor. Cesium georeference orijinini bölgeye koyup double-precision koordinatlarla float hassasiyet sorunlarından kaçındım; hesap, alanı yüklü tutan sabit bir Cesium kamerası ve "arazi oturdu mu" kontrolünden sonra başlıyor.
