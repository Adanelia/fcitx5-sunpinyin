set(SUNPINYIN_SOURCES
    eim.cpp
)
add_fcitx5_addon(sunpinyin ${SUNPINYIN_SOURCES})
target_link_libraries(sunpinyin Fcitx5::Core Fcitx5::Config Fcitx5::Module::Punctuation ${SUNPINYIN_TARGET})
target_compile_definitions(sunpinyin PRIVATE FCITX_GETTEXT_DOMAIN=\"fcitx5-sunpinyin\")
fcitx5_add_i18n_definition(TARGETS sunpinyin)
install(TARGETS sunpinyin DESTINATION "${CMAKE_INSTALL_LIBDIR}/fcitx5")
fcitx5_translate_desktop_file(sunpinyin.conf.in sunpinyin.conf)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/sunpinyin.conf" DESTINATION "${CMAKE_INSTALL_DATADIR}/fcitx5/inputmethod" COMPONENT config)
configure_file(sunpinyin-addon.conf.in.in sunpinyin-addon.conf.in)
fcitx5_translate_desktop_file("${CMAKE_CURRENT_BINARY_DIR}/sunpinyin-addon.conf.in" sunpinyin-addon.conf)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/sunpinyin-addon.conf" RENAME sunpinyin.conf DESTINATION "${FCITX_INSTALL_PKGDATADIR}/addon" COMPONENT config)
