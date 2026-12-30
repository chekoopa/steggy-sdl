# Fossil Challenge: первый фрагмент и Museum

Перенесён игровой цикл первого фрагмента Strategic/Panic: поле, заряды, полёты, сопоставление и падение, бонусы, персонажи, освобождение и сбор фрагмента. SDL-просмотр включает настоящий Museum с галереей всех 15 окаменелостей. Tutorial использует этот backend в сценах 79…98. Кампания ограничена первым фрагментом: закрытие автоматического Museum сообщает о неподдержанном втором фрагменте. Основное меню и сохранения Fossil ещё не подключены.

## Источник и границы

Исходный пользовательский EXE 2.71 имеет SHA256 A593EE42D698D553BECA32BB9A0844FFCC24F03D6365DA93D174FF512A8783A2. Оригинал не запускался. На этапе основы IDA MCP вернул Transport closed; использовались статический objdump и сохранённый псевдокод. Для Museum дополнительно сохранены новые статические экспорты IDA из базы анализа. Свидетельства находятся в build/native-fossil, сведения Tutorial — build/native-tutorial/tutorial-fossil-static.txt и fossil-controller-static.txt. Установка/перенастройка анализаторов не требовалась.

Fossil 408E40 — отдельный потомок общего 404030. Native Kroney получает alternateAlarm43=true (общая модель уже поддерживает setter); при входе Tutorial его duration отдельно становится 100000, hatchPeriod —5000000. Init 40C5F0 всегда использует общую difficulty 2; аргумент 1 выбирает Panic,2 оставляет Strategic. Update 40B420, Draw 408BF0, scene 409DF0, nextEgg 4084B0. В нём нет стадий EndlessDescent и Whirley.

| Первый фрагмент | Strategic | Panic |
| --- | --- | --- |
| WIDTH / pixels |18 /288|18 /288|
| SETUP / EGGWIDTH / ROWS |PIPE /4 /5|PIPE /4 /5|
| COLORS |4|3|
| BONUS |1|1|
| KRONEY |50|20|
| FX / FY |3 /4|3 /4|
| FALLSPEED / FALLSPEEDUP |0.02 /0.01 defaults|0.02 /0.04|

Обе записи задают TRILOBYTE1, изображение images/fossils/trilobyte и offset 104,112. Проверены только fossil 1/part1/PIPE: генерация остальных конфигураций явно отклоняется. Общие алгоритмы маски, движения и очереди покрывают проверенные ветви независимо от будущей таблицы кампании. Полное побитовое совпадение всех конструкторов/декоративных app-часов не заявляется.

## Поле и части ископаемого

PIPE 4086D0 размещает 20 яиц: rows 0…4, columns 2…5, обход по строкам. Каждая выборка общего MT сразу сопровождается SetCell 416590, поэтому варианты динамита расходуют тот же поток между цветами. Получаются lastRow 4 и offscreenY−181. Поле создаётся один раз; общий вход 406160 затем приближает Y к 0 с коэффициентом float 0.05. Готовность задаётся по trunc(Y)>=0, без принудительного floatY=0. Этот уже проверенный общий вход вынесен из EndlessMotion в grid_entrance.h.

Суффиксный Trilobyte_.GIF кодирует три части в RGB: маска 1=red,2=green,4=blue,7=OR всех каналов. Это отдельная схема от обычной blue-alpha маски ImageLoader. fossil_fragment создаёт независимые selected/allParts изображения с сохранённым RGB исходного JPG и заменённой alpha. Для реального первого изображения 188×152 получаются разные части; opaque>10 count red 6273,green 4696,blue 4093,OR 14805.

413A70 переводит выбранную alpha в невидимые клетки 51: проверяет пять точек (центр,±10 по X,±15 по Y), требует строго более 10 у как минимум четырёх. Перед записью 51 удаляются attachments без эффектов и RNG; меняется только младший байт, остальные флаги клетки сохраняются. Якорь 50 в FX 3/FY4 также записывается младшим байтом, без самостоятельного удаления его attachment. lastRow и originY при stamp сохраняются.

Grid::Draw передаёт координаты type 50 через 407FB0. Позиция изображения — actual grid anchor минус offset 104,112; type 51 ничего не рисует. Объект 413CD0 является контейнером изображений и не имеет собственного Update. При отрыве type 50 использует уже перенесённый FallingEgg 414840; host должен обработать уход ниже 650 через 407FD0. У type 51 такого callback нет. Произвольная новая физика фрагмента не добавлялась.

FossilFieldView рисует только проверенный слой 490×480: jungleback, обычные яйца/динамит/искры/egg-bonus и selected-фрагмент. Родитель может добавить перевод+150. Draw восстанавливает clip, не меняет RNG, сетку или анимационные часы. Слой ждёт готовые позы; hatch-jitter пока не входит в эту границу и помеченные клетки требуют отдельного presentation-состояния. Персонажи, стены, кнопки и Museum ещё не составляют здесь полную игровую сцену.

## Заряды и движение

Общий selector 404A70 выделен из EggQueue в selectGridEggColor без изменения алгоритма и используется Stomped/Fossil. Он проверяет обычные цвета последних одиннадцати рядов, сохраняет правила 51-й попытки, снятия exclusion и отдельного MT-fallback. FossilEggQueue 4084B0 применяет pending только при eggType<15. Request 20 проверяет strict bottom>280/range3, затем strict bottom>340, затем range 6==2→Lightbulb 1, иначе range 3+8. Прямой pending присваивается без нового выбора. При type>=15 pending остаётся до подходящего яйца.

Init 40C9EE сохраняет pending, вызывает полный nextEgg, передаёт только type в 401210, удаляет временное яйцо и восстанавливает pending. Поэтому initialCharge возвращает bonus 0 при сохранённом запросе 1. Его RNG расходуется в обычном порядке, включая бонусный выбор, если pending 20. Начальная подача пуста, её selectPending устанавливается отдельно: второй заряд выбирается на первом настоящем Update, сохраняя pending 1 до него.

FossilMotion переносит только playing-стадию 40A770 и реакцию на elapsed Kroney, а не весь Update. Strategic elapsed записывает 33, заменяя остаток прежнего сдвига; каждый тик снимается 1, даже если danger запрещает реальное движение. Без danger Y+=1, при строгом Y>−10 вставляются два ряда и Y−=66. Raise непосредственно эту ступенчатую ветку не запрещает.

Panic elapsed увеличивает float rate на float increment без дополнительного cap. Непрерывный спуск требует raw panic/active364/ready256==1, danger 0 и отсутствия Raise 16. После него независимо применяется impulse 584: Y−=impulse, impulse×float 0.95, сравнение неокруглённого произведения с 1. Этот impulse не останавливается danger или Raise. Порядок drift→scroll→impulse→pendingShift→scroll/decrement сохранён. Сам Raise является более ранней стадией 40B4F3 с предыдущей bonus mask и должен быть подключён владельцем отдельно.

## Проверки основы (предыдущий этап)

Сборка Windows x64 и все 51 CTest прошли. fossil-round проверяет конфигурации, shared MT/динамит, alpha threshold/footprint и верхние флаги; fossil-fragment — каналы, копии, координаты и общий FallingEgg; fossil-motion — вход, Kroney, Strategic/Panic, danger/Raise/raw gates, пороги и scroll; fossil-egg-queue — selector, initial type-only, pending, бонусные пороги и порядок RNG. Существующие проверки Stomped/Endless/сохранений также прошли после выделения общих функций.

Ресурсные проверки:

```powershell
.\build\windows-x64-debug\fossil-fragment-test.exe data-original
.\build\windows-x64-debug\fossil-field-view-test.exe data-original build/windows-x64-debug/fossil-foundation-check
```

Второй тест создаёт BMP до/после native-входа для обеих первых конфигураций, проверяет независимую SDL-композицию, фактический якорь 50, невидимый 51, clip и неизменность состояния. Ключевые кадры просмотрены. Прежние real-assets Tutorial 0…65→Stomped 67 и раздел 67…78/граница 79 повторно прошли.

## Игровой цикл и сбор

FossilRuntime соединяет отдельные Fossil-модели с общими EndlessShots, EggFeeder, Tank, Kroney, TimedBonuses и эффектами. Общий renderer вынесен в CommonFieldView; EndlessView и FossilView подают ему свои состояния. Fossil не наследует симуляцию Endless. Raise использует предыдущие bonusMask/cachedBottom до общей стадии; игра останавливается по game+336, диалогу, паузе и реальному Museum.

Сбор происходит при уходе падающего type 50 ниже 650, а не в момент отрыва. Callback 407FD0 запускает fallen-стадию 40A410: alpha растёт на 5, hold начинается по предыдущему alpha>250, поле поднимается на 2 при cachedBottom>−66. На hold 200 фиксируется raw bonus 100, на 400 запрашивается Museum. Цикл очков/рекордов оболочки ещё не подключён. Type 51 не выдаёт callback. GameOver и затухающая отдача сохраняются отдельно.

FossilSession владеет реальным FossilMuseum. Manual-open 40AD90 открывает галерею без въезда, сохраняет горизонтальную позицию, повторный значок закрывает её. Автоматический 42D000 начинает с Y480, подсветкой и задержкой 64, затем проявляет выбранный фрагмент. Museum 42E460 обновляется перед решением об игровом Update; после ручного закрытия поле продолжает работу в том же тике. Нижние стрелки удерживаются настоящими SDL-виджетами; game+336 останавливает въезд/проявление, но не прокрутку.

Маска собранных частей не записывается досрочно: native 40AED0 делает это при инициализации следующего фрагмента. В первом автоматическом Museum исходная collectedMasks[1] остаётся 0, выбранная часть накладывается постепенно. После его закрытия следующий неподдержанный раунд явно останавливается. Специальная анимация последнего Rex 15/part3 не реализована.

Музей показывает 15 исходных силуэтов, имена/заголовки, исходные кнопки, градиент и обрамление. Фрагмент поля и музейная подсветка используют исходное восьмипроходное расширение контура 436260. Боковая панель остаётся видимой при открытой галерее.

## Запуск

```powershell
.\build\windows-x64-debug\dynomite-fossil-preview.exe --data-dir data-original
.\build\windows-x64-debug\dynomite-fossil-preview.exe --data-dir data-original --mode panic
.\build\windows-x64-debug\dynomite-endless-preview.exe --data-dir data-original --tutorial
```

Мышь наводит и стреляет; значок Museum открывает галерею. R начинает первый фрагмент заново, Space/P включает диагностическую паузу, Escape завершает просмотр. EXE диагностические, в пользовательский ZIP не входят. Пользовательские ресурсы читаются отдельно; оригинальный EXE не запускается.

Новые статические свидетельства сохранены в build/native-fossil (40AD90,40B420,40A410,407FD0,40C5F0 и museum-42CAE0/42D000/42E460/40A930), renderer — build/native-tutorial/fossil-draw-static.txt. Это статический перенос, без новой runtime-сверки с оригиналом. Предыдущий этап и хэши: build/native-fossil/foundation-evidence.json.

## Проверки игрового цикла

Windows x64 Debug собран, все 53 CTest прошли. Новые runtime/session проверки подтверждают отрыв и настоящий уход type 50, точные alpha/hold200/400, raw 100, одноразовый запрос Museum, loss, pause/336, начальную подачу, draw-shake с двумя MT и promptAlpha 612. Ресурсные fossil-view, fossil-museum и fossil-session прошли; ключевые BMP первого поля и Museum просмотрены.

Tutorial-fossil прошёл три маршрута: direct 1002 с закрытием Museum в 98, раннее закрытие до 98 и настоящий Stomped 67…78 с выстрелами 72/74 → Fossil 79. Проверены продолжение RNG, остановка неактивных игр, реальные SDL-кнопки, Museum и граница 99. Прежние базовые/Endless/Stomped Tutorial проверки также прошли. Сцена без FossilFactory сохраняет старую границу 79.

После выделения CommonFieldView все 14 контрольных BMP Endless/эффектов/Whirley побитово совпали с предварительными. Bonus/loss renderer-регрессии и четыре SDL smoke (Endless, Tutorial, Fossil Strategic/Panic) прошли. Fossil smoke проверяет настоящий выстрел, попадание, открытие Museum через SDL, остановку поля и возобновление после закрытия. Оригинальный EXE не запускался, его SHA256 сохранён без изменений.

Результаты/хэши: build/native-fossil/runtime-check-results.json, common-renderer-comparison.json, runtime-evidence.json. Кадры: build/windows-x64-debug/fossil-runtime-check, fossil-museum-check, fossil-session-check и tutorial-fossil-agent-check. Раздел Time Trial 99…111 затем подключён отдельно — [time-trial.md](time-trial.md). Для Fossil следующий шаг — второй фрагмент и продолжение кампании.
