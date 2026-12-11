CMAKE_MINIMUM_REQUIRED(VERSION 3.5 FATAL_ERROR)

PROJECT(fxdiv-download NONE)

INCLUDE(ExternalProject)
ExternalProject_Add(fxdiv
	GIT_REPOSITORY https://github.com/Maratyszcza/FXdiv.git
	GIT_TAG master
	SOURCE_DIR "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FXdiv-source"
	BINARY_DIR "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FXdiv"
	CONFIGURE_COMMAND ""
	BUILD_COMMAND ""
	INSTALL_COMMAND ""
	TEST_COMMAND ""
)
