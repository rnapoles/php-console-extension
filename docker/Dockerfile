ARG PHP_VERSION=8.3
ARG PHP_VARIANT=cli
FROM php:${PHP_VERSION}-${PHP_VARIANT}

RUN apt-get update \
    && apt-get install -y --no-install-recommends $PHPIZE_DEPS bash less gdb valgrind \
    && rm -rf /var/lib/apt/lists/*

RUN ln -sf /usr/bin/bash /bin/sh

WORKDIR /usr/src/console

COPY extension/ ./
COPY tests/ ./tests/

RUN phpize \
    && ./configure --enable-console \
    && make -j"$(nproc)" \
    && make install \
    && echo "extension=console.so" > /usr/local/etc/php/conf.d/99-console.ini

ENV NO_INTERACTION=1 \
    REPORT_EXIT_STATUS=1 \
    TERM=xterm-256color

CMD ["make", "test", "TESTS=tests/"]
