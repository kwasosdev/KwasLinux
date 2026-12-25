KwasLinux

KwasLinux — минималистичный, полностью самодостаточный дистрибутив GNU/Linux для архитектуры x86_64, собираемый с нуля. Система построена на базе стандартной библиотеки musl, ядра Linux 6.18 и собственного пользовательского окружения (userland), написанного на C++, а также включает нативный тулчейн для разработки и сборки программ прямо внутри загруженной ОС.

Архитектура и компоненты

Система использует схему файловой иерархии usr-merge (/bin -> usr/bin, /sbin -> usr/sbin) и загружается в режиме Live (ранний initrd.gz монтирует сжатый образ корневой файловой системы rootfs.sfs на базе SquashFS + Zstd).

Собственный userland (C++ / musl)

• kwasinit (/usr/sbin/init, /init) — система инициализации. Отвечает за монтирование файловых систем, загрузку модулей ядра, настройку сети, дисплея и консоли, работу в Live-режиме, управление процессами и корректное завершение работы.
• ksh (/usr/bin/ksh, /usr/bin/sh) — командная оболочка с собственным парсером, исполнителем, построчным редактором (line_editor) и встроенными командами (builtins).
• kvi (/usr/bin/kvi, /usr/bin/vi) — консольный текстовый редактор.
• corekwas (/usr/bin/corekwas) — мультибинарник базовых файловых и текстовых утилит (аналог Coreutils). Поддерживает 30 апплетов:
[, basename, cat, chmod, cp, cut, dirname, echo, env, false, head, id, install, ln, ls, mkdir, mv, printf, pwd, rm, rmdir, sleep, sort, tail, test, touch, tr, true, uniq, wc.
• kwasutil (/usr/bin/kwasutil) — мультибинарник системных, сетевых и административных утилит (аналог util-linux / procps / kmod / net-tools). Поддерживает 31 апплет:
dhcp, dmesg, find, free, grep, halt, insmod, ip, kill, lsmod, modprobe, mount, ping, poweroff, ps, reboot, rmmod, setfont, shutdown, umount, uname, uptime, basename, dirname, env, install, printf, cpio, depmod, curl, fetch, wget.

Системное окружение и тулчейны

• libs/ — кросс-компилятор x86_64-linux-musl (Binutils 2.43.1, GCC 14.2.0, musl 1.2.5) и статическая криптографическая библиотека MbedTLS 3.6.5 (используется, в частности, для HTTPS в fetch/curl/wget).
• miu/ — нативный тулчейн для самой ОС (Binutils 2.43.1, GNU Make 4.4.1, GCC/G++ 14.2.0), позволяющий компилировать код на C и C++ непосредственно внутри KwasLinux.
• tools/ — набор базовых утилит и инструментов сборки ядра внутри целевой системы: zlib, xz, zstd, gzip, tar, sed, gawk, diffutils, patch, bc, m4, flex, bison, perl, elfutils (libelf), squashfs-tools.
• configs/ — конфигурация ядра Linux (kern.conf), настройки загрузчика GRUB2 (grub.cfg) и консольные шрифты.
• initramfs/etc/ — базовые системные конфигурации (profile, hosts, group, passwd, resolv.conf).

Требования к хост-системе

Для сборки дистрибутива и создания загрузочного образа на хост-машине (Linux x86_64) должны быть установлены:
• Базовые инструменты сборки: bash, make, gcc, g++, tar, wget
• Инструменты упаковки образов: cpio, gzip, squashfs-tools (версии >= 4.4 с обязательной поддержкой сжатия zstd)
• Инструменты для создания ISO: grub-mkrescue (GRUB2) и xorriso
• Для запуска и тестирования: qemu-system-x86_64
Скрипт сборки автоматически загружает исходные коды ядра Linux (6.18.66), тулчейнов, библиотек, а также опциональных пакетов (linux-firmware и проприетарных драйверов NVIDIA 580.105.08) в директорию src/.

Сборка и запуск

Клонируйте репозиторий и перейдите в его корневую директорию:
bash
git clone https://github.com/kwasosdev/KwasLinux.git
cd KwasLinux
chmod +x build.sh
Используйте код с осторожностью.

Полная сборка

Выполняет все этапы: скачивание и сборку ядра, кросс-тулчейна musl, нативного компилятора (miu), утилит (tools), userland-компонентов, упаковку rootfs.sfs и initrd.gz, а также генерацию гибридного образа kwaslinux.iso:
bash
./build.sh build
# или просто ./build.sh
Используйте код с осторожностью.

Запуск в QEMU

• Консольный режим (через последовательный порт ttyS0, без графики):bash
./build.sh run
Используйте код с осторожностью.
• Графический режим (virtio-vga 1280x720, GTK, проброс сети virtio-net):bash
./build.sh run-gui
Используйте код с осторожностью.
• Загрузка с собранного ISO-образа:bash
./build.sh run-iso
Используйте код с осторожностью.
• По умолчанию QEMU выделяется 1024 МБ ОЗУ (при запуске через run/run-gui/run-iso). Изменить объём памяти можно через переменную окружения:bash
KWAS_QEMU_MEM=2048 ./build.sh run-gui
Используйте код с осторожностью.

Частичная сборка и вспомогательные команды

Скрипт build.sh поддерживает гранулярную пересборку отдельных подсистем:

Команда	Описание
./build.sh kernel
	Скачать и собрать ядро Linux (vmlinuz-linux), модули и UAPI-заголовки
./build.sh libs
	Собрать кросс-тулчейн x86_64-linux-musl и mbedtls
./build.sh miu
	Собрать нативные binutils, make и gcc/g++ для целевой системы
./build.sh miugcc / miumake / miubinutils
	Пересобрать конкретный инструмент из состава miu
./build.sh tools
	Собрать системные утилиты и зависимости для сборки ядра (tar, zstd, perl, bison и др.)
./build.sh <компонент>
	Пересобрать kwasinit, ksh, kvi, corekwas или kwasutil и перепаковать образы
./build.sh firmware
	Скачать и распаковать прошивки из linux-firmware (GPU, Wi-Fi, Ethernet)
./build.sh nvidia
	Скачать, скомпилировать модули ядра NVIDIA и включить их в образ
./build.sh pack
	Пересобрать rootfs.sfs и initrd.gz из уже скомпилированных бинарников
./build.sh iso
	Собрать загрузочный образ kwaslinux.iso
./build.sh clean
	Удалить все артефакты сборки, распакованные исходники и сгенерированные образы

Частичная сборка и вспомогательные командыЭкспортировать в Таблицы

Лицензия

Проект распространяется под лицензией GNU General Public License v3.0. Подробности приведены в файле LICENSE.
