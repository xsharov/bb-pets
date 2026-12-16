## Follow BB and Codex from one desktop pet

Pip, a tiny blue courier, sits on your Mac or Windows desktop. A stack of cards shows when an agent is working, needs an answer, has failed or has a result you haven't read. You can also use a pet from your local BB, Codex or Claude collection.

- Click the paw at the bottom of the BB sidebar to hide, show or reopen the pet.
- Choose BB, Codex or both in **Follow Harness** in the plugin settings or the pet menu. BB is selected by default.
- Hover over the stack to see up to four threads. Scroll for more. Click a card to return to the thread in its app.
- Click the pencil to start a new thread. With both apps selected, use the bb or Codex logo instead. The button on the right hides the cards and shows a count on the bell.
- Drag your pet to move it. Hold Option on Mac or Alt on Windows as you release to snap to an edge. Right-click to change the pet, size or language.
- Press Control+Option+P on Mac or Ctrl+Alt+P on Windows to hide or show the pet. Hide thread titles in the plugin settings before sharing your screen.

## What you need

Use BB Desktop 0.52 or later on macOS 13+ (Apple Silicon or Intel) or Windows 10 or 11 x64. BB needs Git and a desktop session on the computer hosting the BB server. The Mac app has an ad hoc signature and is not notarized by Apple. The Windows executable is unsigned.

BB threads come from the BB SDK. Optional Codex support reads thread metadata and read receipts from the local ChatGPT desktop app's SQLite indexes. This integration is experimental. Waiting for input can appear as working if the app keeps its server private. The pet receives statuses, IDs, timestamps and optional titles. It does not fetch conversation transcripts or change your Codex or Claude settings.

If you're upgrading from BB Pets 0.1 or 0.2, see the [migration steps](https://github.com/xsharov/bb-pets#upgrading-from-bb-pets-01-or-02) before installing.

## По-русски

Питомец на рабочем столе macOS или Windows показывает, где агент работает, ждёт ответа, остановился с ошибкой или уже закончил. В **Follow Harness** выберите BB, Codex или оба приложения. Нажмите карточку, чтобы перейти в чат. Карандаш открывает новый чат. Если выбраны оба приложения, вместо карандаша появятся два логотипа. Кнопка справа скрывает карточки и показывает счётчик уведомлений.

По умолчанию включён только BB. Экспериментальная поддержка Codex использует локальные индексы приложения ChatGPT в режиме чтения. Если нет общего подключения к серверу Codex, во время ожидания ответа может отображаться статус «В работе».

Лапка внизу боковой панели BB скрывает или показывает питомца и снова открывает его после закрытия через меню. Правый клик по питомцу открывает выбор персонажа, размера и языка. Чтобы скрыть или вернуть питомца с клавиатуры, нажмите Control+Option+P на Mac или Ctrl+Alt+P в Windows. В настройках плагина можно скрыть названия чатов и выбрать тему.

Нужны BB Desktop 0.52 или новее, Git и локальный рабочий стол на компьютере с сервером BB. Поддерживаются macOS 13 и новее на Apple Silicon и Intel, а также Windows 10 и 11 x64. Приложение для Mac подписано локально (ad hoc) и не проходило нотарификацию Apple. Файл для Windows не подписан.

[Инструкция и перенос настроек](https://github.com/xsharov/bb-pets/blob/master/README.ru.md)
