#include "i18n.h"

namespace cp {

namespace {

const Strings kEnglish = {
    L"{} thread",
    L"Working",
    L"Starting",
    L"Stopping",
    L"Running a command",
    L"Background agent working",
    L"Planning",
    L"Queued",
    L"Running a workflow",
    L"Waiting for the host",
    L"Done",
    L"Needs your input",
    L"Stopped with an error",
    L"Hi, I'm {}",
    L"I’ll let you know when a thread needs you.",
    L"Pet",
    L"No pets found",
    L"v2-plus (experimental)",
    L"No compatible v2-plus pets found. Add a pet with a 24 × 11 PNG or WebP sheet to the pets folder and try again.",
    L"Size",
    L"Small",
    L"Medium",
    L"Large",
    L"Huge",
    L"Show activity",
    L"Follow the cursor",
    L"Follow Harness",
    L"Open BB",
    L"Open Codex",
    L"Could not open Codex. Check that the ChatGPT desktop app is installed.",
    L"Open pets folder",
    L"Pets folder",
    L"Language",
    L"Hide pet",
    L"Close pet",
    L"Open thread",
    L"Dismiss",
    L"Mute this thread",
    L"Unmute all threads",
    L"Show pet",
    L"Show thread titles",
    L"Notification theme",
    L"System default",
    L"Light",
    L"Dark",
    L"Codex Pets couldn’t start its local service. Extract the entire archive and try again.",
    L"This pet uses a WebP spritesheet, but the WebP codec is not installed.\nInstall \"WebP Image Extensions\" from Microsoft Store.",
    L"Could not load the pet spritesheet:\n{}",
};

const Strings kRussian = {
    L"Чат {}",
    L"В работе",
    L"Запускается",
    L"Останавливается",
    L"Выполняет команду",
    L"Фоновый агент работает",
    L"Составляет план",
    L"В очереди",
    L"Выполняет сценарий",
    L"Ждёт подключения компьютера",
    L"Готово",
    L"Нужно ваше участие",
    L"Остановлено с ошибкой",
    L"Привет, я {}",
    L"Подскажу, когда в чате нужен ответ.",
    L"Питомец",
    L"Питомцы не найдены",
    L"v2-plus (экспериментальный режим)",
    L"Подходящих питомцев v2-plus нет. Добавьте в папку питомца с PNG или WebP формата 24 × 11 и попробуйте снова.",
    L"Размер",
    L"Маленький",
    L"Средний",
    L"Большой",
    L"Огромный",
    L"Показывать активность",
    L"Следить за курсором",
    L"Следить за чатами",
    L"Открыть BB",
    L"Открыть Codex",
    L"Не удалось открыть Codex. Проверьте, установлено ли приложение ChatGPT.",
    L"Открыть папку питомцев",
    L"Папка с питомцами",
    L"Язык",
    L"Спрятать питомца",
    L"Закрыть питомца",
    L"Открыть чат",
    L"Скрыть уведомление",
    L"Отключить уведомления чата",
    L"Включить уведомления всех чатов",
    L"Показать питомца",
    L"Показывать названия чатов",
    L"Тема уведомлений",
    L"Как в системе",
    L"Светлая",
    L"Тёмная",
    L"Не удалось запустить локальную службу Codex Pets. Распакуйте архив целиком и попробуйте ещё раз.",
    L"Спрайтшит питомца в формате WebP, но кодек WebP не установлен.\nУстановите «Расширения для изображений WebP» из Microsoft Store.",
    L"Не удалось загрузить спрайтшит питомца:\n{}",
};

Language g_language = Language::English;

}

void SetLanguage(Language language) {
    g_language = language;
}

Language CurrentLanguage() {
    return g_language;
}

const Strings& Text() {
    return g_language == Language::Russian ? kRussian : kEnglish;
}

std::wstring Format(std::wstring_view pattern, std::wstring_view value) {
    std::wstring result(pattern);
    const size_t placeholder = result.find(L"{}");
    if (placeholder == std::wstring::npos) {
        return result;
    }
    if (!value.empty()) {
        result.replace(placeholder, 2, value);
        return result;
    }
    size_t start = placeholder;
    while (start > 0 && (result[start - 1] == L' ' || result[start - 1] == L':')) {
        --start;
    }
    result.erase(start, placeholder + 2 - start);
    return result;
}

std::wstring DescribeActivity(std::string_view activity) {
    const Strings& text = Text();
    if (activity == "starting") return text.starting;
    if (activity == "stopping") return text.stopping;
    if (activity == "command") return text.runningCommand;
    if (activity == "agent") return text.agent;
    if (activity == "planning") return text.planning;
    if (activity == "queued") return text.queued;
    if (activity == "workflow") return text.workflow;
    return text.working;
}

}
