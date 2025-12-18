# Build the app, using the HAL
find_package(ALSA REQUIRED)

include_directories(include)
file(GLOB MY_SOURCES "src/*.c")
add_executable(main ${MY_SOURCES})

# Make use of the HAL library
target_link_libraries(main LINK_PRIVATE hal)
target_link_libraries(main PRIVATE hal gpiod)
target_link_libraries(main LINK_PRIVATE asound)
target_link_libraries(hal PRIVATE ${ALSA_LIBRARIES})
target_include_directories(hal PUBLIC ${ALSA_INCLUDE_DIRS})

set(MAIN_PUB_DIR "$ENV{HOME}/ensc351/public/myApps")
set(MAIN_WAVE_DEST "${MAIN_PUB_DIR}/main-wav-files")
set(LOCAL_WAVE_DIR "${CMAKE_SOURCE_DIR}/wave-files")



add_custom_command(TARGET main POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${MAIN_PUB_DIR}"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${MAIN_WAVE_DEST}"
  COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:main>" "${MAIN_PUB_DIR}/main"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${LOCAL_WAVE_DIR}" "${MAIN_WAVE_DEST}"
  COMMENT "Copying main, main-wav-files ${MAIN_PUB_DIR}"
)