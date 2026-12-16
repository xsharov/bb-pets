# v2-plus

**Включение.** В BB Pets и Codex Pets режим выключен по умолчанию. Нажмите правой кнопкой на питомца и выберите **Открыть папку питомцев**. Добавьте подпапку с файлами ниже, затем включите **v2-plus (экспериментальный режим)** в том же меню. Список **Питомец** покажет только совместимые листы. Чтобы вернуться к v1/v2, снимите галочку. Приложение запоминает выбор для каждого режима.

**Enable the mode.** BB Pets and Codex Pets start with v2-plus off. Right-click the pet, choose **Open pets folder**, add a subfolder with the files below and check **v2-plus (experimental)**. The **Pet** menu now lists only compatible sheets. Uncheck the switch to return to v1/v2. Each mode remembers its last selection.

**Русский.** Экспериментальный формат BB Pets. Сохраните прозрачный PNG или WebP размером **4608 × 2288 пикселей** рядом с `pet.json`. Сетка состоит из **24 столбцов и 11 строк** без полей и промежутков. Размер ячейки **192 × 208 пикселей**. При масштабировании сохраняйте пропорции ячейки 12∶13 и целое число пикселей. Строки и столбцы нумеруются с нуля, начиная с левого верхнего угла.

**English.** This experimental BB Pets format uses a transparent **4608 × 2288 px** PNG or WebP next to `pet.json`. Pack **24 columns and 11 rows** of **192 × 208 px** cells with no padding or gaps. Scaled sheets must keep the 12∶13 cell aspect ratio and whole pixel dimensions. Rows and columns start at zero in the upper left.

## `pet.json`

```json
{
  "id": "pixel",
  "displayName": "Pixel",
  "spriteVersion": "v2-plus",
  "spritesheetPath": "spritesheet.webp",
  "animationDurationMs": 3000
}
```

## Анимации / Animations

По умолчанию все девять анимаций проигрывают **24 кадра за 3 секунды** (8 кадров/с, 125 мс на кадр). Задайте общую длительность в `animationDurationMs` от 400 до 10000 мс. Если значение отсутствует или выходит за пределы диапазона, используется 3000 мс. Взгляд от этой настройки не зависит.

Разместите кадры слева направо. Не повторяйте первый кадр в конце. Действие проигрывается один раз, затем питомец возвращается к зацикленному `idle` в том же темпе.

All nine animations play **24 frames in 3 seconds** by default (8 fps, 125 ms per frame). Set `animationDurationMs` between 400 and 10000 ms. Missing or out-of-range values default to 3000 ms. Gaze directions are independent of this setting.

Place frames left to right and omit the duplicate closing frame. Each action plays once, then the pet returns to looping `idle` at the same speed.

| Строка / Row | Анимация / Animation | Кадры / Frames |
| ---: | --- | ---: |
| 0 | `idle` | 24 |
| 1 | `running-right` | 24 |
| 2 | `running-left` | 24 |
| 3 | `waving` | 24 |
| 4 | `jumping` | 24 |
| 5 | `failed` | 24 |
| 6 | `waiting` | 24 |
| 7 | `running` | 24 |
| 8 | `review` | 24 |
| 9 | `look-00` … `look-23` | 24 × 1 |
| 10 | `look-24` … `look-47` | 24 × 1 |

## Взгляд / Look

Последние две строки содержат **48 направлений** по одному статичному кадру на каждое. Отсчитывайте углы от вертикали вверх по часовой стрелке с шагом **7,5°**. При переносе из v2 умножьте индекс старой позы на три. Между каждой парой соседних поз добавьте две новые, включая переход от `look-45` к `look-00`.

The last two rows hold **48 directions**, one still per direction. Start at straight up and turn clockwise in **7.5°** steps. To reuse v2 poses, multiply each old index by three. Add two poses between each pair, including the wrap from `look-45` to `look-00`.

| Столбец / Column | Строка / Row 9 | ° | Строка / Row 10 | ° |
| ---: | --- | ---: | --- | ---: |
| 0 | `look-00` | 0° ↑ | `look-24` | 180° ↓ |
| 1 | `look-01` | 7.5° | `look-25` | 187.5° |
| 2 | `look-02` | 15° | `look-26` | 195° |
| 3 | `look-03` | 22.5° | `look-27` | 202.5° |
| 4 | `look-04` | 30° | `look-28` | 210° |
| 5 | `look-05` | 37.5° | `look-29` | 217.5° |
| 6 | `look-06` | 45° ↗ | `look-30` | 225° ↙ |
| 7 | `look-07` | 52.5° | `look-31` | 232.5° |
| 8 | `look-08` | 60° | `look-32` | 240° |
| 9 | `look-09` | 67.5° | `look-33` | 247.5° |
| 10 | `look-10` | 75° | `look-34` | 255° |
| 11 | `look-11` | 82.5° | `look-35` | 262.5° |
| 12 | `look-12` | 90° → | `look-36` | 270° ← |
| 13 | `look-13` | 97.5° | `look-37` | 277.5° |
| 14 | `look-14` | 105° | `look-38` | 285° |
| 15 | `look-15` | 112.5° | `look-39` | 292.5° |
| 16 | `look-16` | 120° | `look-40` | 300° |
| 17 | `look-17` | 127.5° | `look-41` | 307.5° |
| 18 | `look-18` | 135° ↘ | `look-42` | 315° ↖ |
| 19 | `look-19` | 142.5° | `look-43` | 322.5° |
| 20 | `look-20` | 150° | `look-44` | 330° |
| 21 | `look-21` | 157.5° | `look-45` | 337.5° |
| 22 | `look-22` | 165° | `look-46` | 345° |
| 23 | `look-23` | 172.5° | `look-47` | 352.5° |

## Подбор скорости / Timing preview

```sh
node tools/preview-v2-plus.mjs path/to/pet release/preview.html
```

Откройте полученный HTML в браузере. В нём уже есть спрайтшит. Ползунок меняет длительность всех девяти анимаций, а миниатюры показывают один и тот же номер кадра. Пробел ставит воспроизведение на паузу, стрелки переключают кадры. Чтобы перенести выбранный темп в BB Pets, нажмите **Сохранить pet.json**, положите файл рядом со спрайтшитом и перезапустите плагин.

Open the generated HTML file in a browser. It includes the sheet. Adjust the common duration and compare the same frame across all nine thumbnails. Press Space to pause or use the arrow keys to step through frames. To apply the timing to BB Pets, click **Сохранить pet.json**, put the downloaded manifest beside the sheet and restart the plugin.

## Сборка с Gaze / Gaze package

Для экспериментальной сборки положите WebP в `release/pets/sheet-gaze/spritesheet.webp` и выполните `npm run package:v2-plus`. В этом ZIP режим тоже выключен по умолчанию. При первом включении v2-plus приложение выберет Gaze, затем будет восстанавливать последний выбор. Pip доступен в обычном режиме. Обычная команда `npm run package` не включает этот локальный WebP.

For the experimental build, put the WebP at `release/pets/sheet-gaze/spritesheet.webp` and run `npm run package:v2-plus`. This ZIP also starts with v2-plus off. It selects Gaze the first time you enable v2-plus and restores your last selection thereafter. Pip is available in normal mode. The standard `npm run package` excludes this local WebP.
