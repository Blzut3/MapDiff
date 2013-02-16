find_package(Qt4 COMPONENTS QtCore QtGui REQUIRED)
include(${QT_USE_FILE})

include_directories(${QT_INCLUDES} ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(mapdiff
	main.cpp
	mapdiff.cpp
	wad.cpp
)

target_link_libraries(mapdiff ${QT_LIBRARIES})
set_target_properties(mapdiff PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
