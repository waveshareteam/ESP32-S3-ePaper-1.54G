idf_component_register(
    SRCS 
        "DEV_Config.c"
        "GUI_Paint.c"
        "GUI_BMPfile.c"
        "Fonts/font.c"
        "Fonts/fonts.c"
    INCLUDE_DIRS 
        "."
        "Fonts"
    REQUIRES 
        driver
        fatfs
        esp_timer 
        axpPower
    EMBED_FILES
        "Fonts/Font12/font12EN.FON"
        "Fonts/Font18/font18EN.FON"
        "Fonts/Font18/UTF_font18CH.FON"
)

target_compile_definitions(${COMPONENT_LIB} PRIVATE
    EPD_FONT12EN_EMBEDDED=1
    EPD_FONT18EN_EMBEDDED=1
    EPD_FONT18_UTF_CH_EMBEDDED=1
)
