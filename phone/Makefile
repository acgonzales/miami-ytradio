APP := miami_ytradio
APP_CFLAGS := -I../vendor/yt/third_party/yyjson
APP_SRCS := radio.c ../vendor/yt/third_party/yyjson/yyjson.c
include FruitBasket/sdk/app.mk

build/$(APP).elf: radio.h
build/screen.h build/app_gen.h build/pictures.h build/app.json: ../assets/app-icon0.png
