# Fossil Challenge: основа режима

Перенесены первые конфигурации Strategic/Panic, генератор PIPE, маски и размещение фрагмента, отдельный выбор заряда и playing-стадия движения. Добавлен SDL-слой поля для проверки пользовательских изображений. Это компоненты будущего FossilRuntime, а не завершённый режим: общая сцена/персонажи, полный цикл освобождения и сбора фрагмента, Museum и его Tutorial-factory ещё предстоят. Доступный SDL-Tutorial сохраняет сцены0…78 и останавливается перед79.

## Источник и границы

Исходный пользовательский EXE2.71 имеет SHA256 A593EE42D698D553BECA32BB9A0844FFCC24F03D6365DA93D174FF512A8783A2. Оригинал не запускался. IDA MCP вернул Transport closed; новые выводы получены обычным статическим objdump и сверены с сохранённым псевдокодом. Свидетельства находятся в build/native-fossil, сведения Tutorial — build/native-tutorial/tutorial-fossil-static.txt и fossil-controller-static.txt. Установка/перенастройка анализаторов не требовалась.

Fossil408E40 — отдельный потомок общего404030. Native Kroney получает alternateAlarm43=true (общая модель уже поддерживает setter); при входе Tutorial его duration отдельно становится100000, hatchPeriod —5000000. Init40C5F0 всегда использует общую difficulty2; аргумент1 выбирает Panic,2 оставляет Strategic. Update40B420, Draw408BF0, scene409DF0, nextEgg4084B0. В нём нет стадий EndlessDescent и Whirley.

| Первый фрагмент | Strategic | Panic |
| --- | --- | --- |
| WIDTH / pixels |18 /288|18 /288|
| SETUP / EGGWIDTH / ROWS |PIPE /4 /5|PIPE /4 /5|
| COLORS |4|3|
| BONUS |1|1|
| KRONEY |50|20|
| FX / FY |3 /4|3 /4|
| FALLSPEED / FALLSPEEDUP |0.02 /0.01 defaults|0.02 /0.04|

Обе записи задают TRILOBYTE1, изображение images/fossils/trilobyte и offset104,112. Проверены только fossil1/part1/PIPE: генерация остальных конфигураций явно отклоняется. Общие алгоритмы маски, движения и очереди покрывают проверенные ветви независимо от будущей таблицы кампании. Полное побитовое совпадение всех конструкторов/декоративных app-часов не заявляется.

## Поле и части ископаемого

PIPE4086D0 размещает20 яиц: rows0…4, columns2…5, обход по строкам. Каждая выборка общего MT сразу сопровождается SetCell416590, поэтому варианты динамита расходуют тот же поток между цветами. Получаются lastRow4 и offscreenY−181. Поле создаётся один раз; общий вход406160 затем приближает Y к0 с коэффициентом float0.05. Готовность задаётся по trunc(Y)>=0, без принудительного floatY=0. Этот уже проверенный общий вход вынесен из EndlessMotion в grid_entrance.h.

Суффиксный Trilobyte_.GIF кодирует три части в RGB: маска1=red,2=green,4=blue,7=OR всех каналов. Это отдельная схема от обычной blue-alpha маски ImageLoader. fossil_fragment создаёт независимые selected/allParts изображения с сохранённым RGB исходного JPG и заменённой alpha. Для реального первого изображения188×152 получаются разные части; opaque>10 count red6273,green4696,blue4093,OR14805.

413A70 переводит выбранную alpha в невидимые клетки51: проверяет пять точек (центр,±10 по X,±15 по Y), требует строго более10 у как минимум четырёх. Перед записью51 удаляются attachments без эффектов и RNG; меняется только младший байт, остальные флаги клетки сохраняются. Якорь50 в FX3/FY4 также записывается младшим байтом, без самостоятельного удаления его attachment. lastRow и originY при stamp сохраняются.

Grid::Draw передаёт координаты type50 через407FB0. Позиция изображения — actual grid anchor минус offset104,112; type51 ничего не рисует. Объект413CD0 является контейнером изображений и не имеет собственного Update. При отрыве type50 использует уже перенесённый FallingEgg414840; host должен обработать уход ниже650 через407FD0. У type51 такого callback нет. Произвольная новая физика фрагмента не добавлялась.

FossilFieldView рисует только проверенный слой490×480: jungleback, обычные яйца/динамит/искры/egg-bonus и selected-фрагмент. Родитель может добавить перевод+150. Draw восстанавливает clip, не меняет RNG, сетку или анимационные часы. Слой ждёт готовые позы; hatch-jitter пока не входит в эту границу и помеченные клетки требуют отдельного presentation-состояния. Персонажи, стены, кнопки и Museum ещё не составляют здесь полную игровую сцену.

## Заряды и движение

Общий selector404A70 выделен из EggQueue в selectGridEggColor без изменения алгоритма и используется Stomped/Fossil. Он проверяет обычные цвета последних одиннадцати рядов, сохраняет правила51-й попытки, снятия exclusion и отдельного MT-fallback. FossilEggQueue4084B0 применяет pending только при eggType<15. Request20 проверяет strict bottom>280/range3, затем strict bottom>340, затем range6==2→Lightbulb1, иначе range3+8. Прямой pending присваивается без нового выбора. При type>=15 pending остаётся до подходящего яйца.

Init40C9EE сохраняет pending, вызывает полный nextEgg, передаёт только type в401210, удаляет временное яйцо и восстанавливает pending. Поэтому initialCharge возвращает bonus0 при сохранённом запросе1. Его RNG расходуется в обычном порядке, включая бонусный выбор, если pending20. Это отдельно от пока не собранного полного constructor/feeder lifecycle.

FossilMotion переносит только playing-стадию40A770 и реакцию на elapsed Kroney, а не весь Update. Strategic elapsed записывает33, заменяя остаток прежнего сдвига; каждый тик снимается1, даже если danger запрещает реальное движение. Без danger Y+=1, при строгом Y>−10 вставляются два ряда и Y−=66. Raise непосредственно эту ступенчатую ветку не запрещает.

Panic elapsed увеличивает float rate на float increment без дополнительного cap. Непрерывный спуск требует raw panic/active364/ready256==1, danger0 и отсутствия Raise16. После него независимо применяется impulse584: Y−=impulse, impulse×float0.95, сравнение неокруглённого произведения с1. Этот impulse не останавливается danger или Raise. Порядок drift→scroll→impulse→pendingShift→scroll/decrement сохранён. Сам Raise является более ранней стадией40B4F3 с предыдущей bonus mask и должен быть подключён владельцем отдельно.

## Проверки и следующий этап

Сборка Windows x64 и все51 CTest прошли. fossil-round проверяет конфигурации, shared MT/динамит, alpha threshold/footprint и верхние флаги; fossil-fragment — каналы, копии, координаты и общий FallingEgg; fossil-motion — вход, Kroney, Strategic/Panic, danger/Raise/raw gates, пороги и scroll; fossil-egg-queue — selector, initial type-only, pending, бонусные пороги и порядок RNG. Существующие проверки Stomped/Endless/сохранений также прошли после выделения общих функций.

Ресурсные проверки:

```powershell
.\build\windows-x64-debug\fossil-fragment-test.exe data-original
.\build\windows-x64-debug\fossil-field-view-test.exe data-original build/windows-x64-debug/fossil-foundation-check
```

Второй тест создаёт BMP до/после native-входа для обеих первых конфигураций, проверяет независимую SDL-композицию, фактический якорь50, невидимый51, clip и неизменность состояния. Ключевые кадры просмотрены. Прежние real-assets Tutorial0…65→Stomped67 и раздел67…78/граница79 повторно прошли.

Далее: собрать FossilRuntime из общих actors/flights/effects и этих моделей; подключить отрыв/сбор50 и fallen-стадию; затем настоящий Museum controller42CAE0 и фабрику Tutorial79…98. В Tutorial все79…98 блокируют игровую стрельбу,93 ждёт реальный указатель Museum+784, а98 выбирает Continue или ожидание закрытия по состоянию Museum на входе. Непроверенный Museum не заменяется фиктивным флагом или окном. Свидетельства и хэши — build/native-fossil/foundation-evidence.json.
