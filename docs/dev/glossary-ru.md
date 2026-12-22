# Russian glossary

One word for one thing, everywhere in the interface. The file src/ui/lang/ru.txt follows it; when you add a text,
look here first, and add a line here when you choose a new word. Check the whole set with
`python tools/dev/i18n_check.py` (it must report nothing missing).

## Voice of the text

Short plain sentences, as in a well-made old program. Polite plural "вы", lowercase. Buttons and menu items are
imperative ("Открыть", not "Открытие"). Hints say what the thing does ("Играет мелодию"), not what it is. No
exclamation marks, no em dashes, no bullet glyphs. "ё" is written where it belongs. Quotes are « ». Units and chip
names stay as they are (MA-3, FM, PCM, kHz is written "кГц", Hz "Гц", ms "мс", s "с", dB "дБ", B/KB/MB "Б/КБ/МБ").
Counted words are written so that no plural form is needed: "Ошибок: %d", "Найдено страниц: %d".

## Music and the tune

| English | Russian | Note |
|---|---|---|
| tune | мелодия | the open document; "project" is the file kind: проект |
| ringtone | рингтон | the finished file for a phone |
| channel | канал | |
| pattern | паттерн | |
| playlist | плейлист | |
| clip | клип | a pattern placed in the playlist |
| piano roll | пиано-ролл | declined: в пиано-ролле |
| step | шаг | the grid of the channel rack; "snap step" is шаг привязки |
| snap | привязка | |
| note | нота | |
| velocity | сила нажатия | "Сила" alone where a label is short |
| tempo, bar, beat | темп, такт, доля | meter is "размер" |
| tick | тик | |
| chord, arpeggio, strum | аккорд, арпеджио, перебор | |
| quantize | квантование | |
| transpose | транспонирование | semitone: полутон, octave: октава |
| mute, solo | заглушить, соло | unmute: включить звук |
| pan | панорама | "Пан" only in a narrow column |
| volume | громкость | |
| pitch bend | питч-бенд | |
| controller | контроллер | a controller point: точка контроллера |
| event | событие | |
| lane | дорожка | "дорожка параметров"; a MIDI track is also дорожка |
| row (playlist) | строка | |
| undo, redo | отменить, вернуть | the undo labels are neuter nouns: "изменение чипа" |

## Chips and voices

| English | Russian | Note |
|---|---|---|
| chip | чип | the sound chip of a phone |
| handset, phone | телефон, трубка | трубка only where a lamp or motor is meant |
| lamp, motor | лампа, вибромотор | |
| voice | голос | the sound of a channel; "preset" is встроенный голос |
| make it my own | сделать своим | |
| operator, algorithm | оператор, алгоритм | |
| envelope | огибающая | attack, decay, sustain, release: атака, спад, удержание, отпускание |
| wavetable | волновая таблица | waveform: форма волны |
| engine | движок | the emulator files of Yamaha |
| instrument | инструмент | the sound of a channel of a MIDI tune; a chip has голоса |
| MIDI tune | мелодия MIDI | |
| sound bank | банк звуков | a SoundFont or DLS file |
| drum kit | набор ударных | |
| reverb, chorus | реверберация, хорус | a send: посыл на реверберацию |
| player | проигрыватель | a program or device that plays files; плеер only for the strip in the browser |
| sample | сэмпл | the window is "Сэмплы"; one recording in running text is "звук" |
| stream | поток | streaming PCM: потоковый PCM |
| speech | речь | script: сценарий; kana, romaji: кана, ромадзи; pinyin: пиньинь |
| picture, words | картинка, слова | the screen of the handset: экран телефона |
| words that light up (karaoke) | слова загораются | lit letters, lit background: горящие буквы, горящий фон; tap the words in: отстучать слова; a tap: отметка |

## Program

| English | Russian | Note |
|---|---|---|
| window | окно | dialog: окно, not "диалог" |
| browser | браузер | the file browser |
| inspector | инспектор | chunk: блок; field: поле |
| problems, error, warning, advice | проблемы, ошибка, предупреждение, совет | |
| recipe | рецепт | the saved settings of a batch run |
| fit to the chip | подгонка под чип | |
| export | экспорт | save as MIDI or sound |
| render | записать (звук) | "Rendering" is "Идёт запись" |
| settings, hint | настройки, подсказка | |
| click, double-click, right-click | щёлкнуть, двойной щелчок, правый щелчок | drag: потянуть; drag and drop: перетащить |
| folder, file | папка, файл | |

## Added in the last pass

| English | Russian | Note |
|---|---|---|
| beats per minute | уд/мин in sentences with a number; "ударов в минуту" as a caption | no plural needed |
| tap (the beat, the words) | отстучать | one word for the button and the sentences |
| voice library, library file | библиотека голосов | a file of voices; the folder is "папка голосов" |
| give a voice to a channel | отдать голос каналу | the browser's double click and drop |
| About this tune (the table of what it holds) | Состав мелодии | the Song window's section is "О мелодии" |
| Key (shift of what you hear) | СДВИГ | "Тональность" is the key of the scale in the piano roll |
| engine setup | настройка звуковых движков | engine = движок |
| History | История | one undo step is a "шаг" |

Rules found in the pass: a sentence that counts something is written with plural groups ({1#нота|ноты|нот}) when the source key has them; where the key has none, the Russian puts the number after a colon ("Каналов: %d") so that it never needs a form. A place in the tune ("bar 3, beat 2") reaches the sentence as "такт 3, доля 2": write it after a colon or in brackets, never after "в". A hint is an infinitive ("Показать или скрыть"), a statement to the user is the polite imperative ("Выберите папку").
