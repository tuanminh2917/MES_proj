# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file LICENSE.rst or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION ${CMAKE_VERSION}) # this file comes with cmake

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FP16-source")
  file(MAKE_DIRECTORY "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FP16-source")
endif()
file(MAKE_DIRECTORY
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FP16"
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FP16-download/fp16-prefix"
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FP16-download/fp16-prefix/tmp"
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FP16-download/fp16-prefix/src/fp16-stamp"
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FP16-download/fp16-prefix/src"
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FP16-download/fp16-prefix/src/fp16-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FP16-download/fp16-prefix/src/fp16-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_aarch64/FP16-download/fp16-prefix/src/fp16-stamp${cfgdir}") # cfgdir has leading slash
endif()
