# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file LICENSE.rst or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION ${CMAKE_VERSION}) # this file comes with cmake

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_host/neon2sse")
  file(MAKE_DIRECTORY "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_host/neon2sse")
endif()
file(MAKE_DIRECTORY
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_host/_deps/neon2sse-build"
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_host/_deps/neon2sse-subbuild/neon2sse-populate-prefix"
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_host/_deps/neon2sse-subbuild/neon2sse-populate-prefix/tmp"
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_host/_deps/neon2sse-subbuild/neon2sse-populate-prefix/src/neon2sse-populate-stamp"
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_host/_deps/neon2sse-subbuild/neon2sse-populate-prefix/src"
  "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_host/_deps/neon2sse-subbuild/neon2sse-populate-prefix/src/neon2sse-populate-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_host/_deps/neon2sse-subbuild/neon2sse-populate-prefix/src/neon2sse-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/run/media/asus/Data/HUST/multimedia_embedded_systems/term_project/pi_person_project/build_tflite_host/_deps/neon2sse-subbuild/neon2sse-populate-prefix/src/neon2sse-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
