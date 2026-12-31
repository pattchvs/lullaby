# Fredoka (titles) and Nunito (interface), SIL Open Font License 1.1.
# Static weights made from the Google Fonts variable fonts, so every
# platform's font backend sees ordinary families and weights.
set(INSTALL_DESTINATION "share/synfig/fonts")
set(FONT_FILES
	Fredoka-Medium.ttf
	Fredoka-SemiBold.ttf
	Fredoka-Bold.ttf
	Nunito-Regular.ttf
	Nunito-Medium.ttf
	Nunito-SemiBold.ttf
	Nunito-Bold.ttf
	Fredoka-OFL.txt
	Nunito-OFL.txt
)

foreach(FONT_FILE ${FONT_FILES})
	configure_file(${FONT_FILE} ${SYNFIG_BUILD_ROOT}/${INSTALL_DESTINATION}/${FONT_FILE} COPYONLY)
endforeach()

install(FILES ${FONT_FILES}
	DESTINATION ${INSTALL_DESTINATION}
)
