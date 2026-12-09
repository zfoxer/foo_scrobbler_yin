#----------------------------------------------------------------
# Generated CMake target import file for configuration "Release".
#----------------------------------------------------------------

# Commands may need to know the format version.
set(CMAKE_IMPORT_FILE_VERSION 1)

# Import target "Fooyin::Utils" for configuration "Release"
set_property(TARGET Fooyin::Utils APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(Fooyin::Utils PROPERTIES
  IMPORTED_LINK_DEPENDENT_LIBRARIES_RELEASE "Qt6::DBus"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/lib/fooyin/libfooyin_utils.so.0.0.0"
  IMPORTED_SONAME_RELEASE "libfooyin_utils.so.0.0.0"
  )

list(APPEND _cmake_import_check_targets Fooyin::Utils )
list(APPEND _cmake_import_check_files_for_Fooyin::Utils "${_IMPORT_PREFIX}/lib/fooyin/libfooyin_utils.so.0.0.0" )

# Import target "Fooyin::Core" for configuration "Release"
set_property(TARGET Fooyin::Core APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(Fooyin::Core PROPERTIES
  IMPORTED_LINK_DEPENDENT_LIBRARIES_RELEASE "QCoro6::Core"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/lib/fooyin/libfooyin_core.so.0.0.0"
  IMPORTED_SONAME_RELEASE "libfooyin_core.so.0.0.0"
  )

list(APPEND _cmake_import_check_targets Fooyin::Core )
list(APPEND _cmake_import_check_files_for_Fooyin::Core "${_IMPORT_PREFIX}/lib/fooyin/libfooyin_core.so.0.0.0" )

# Import target "Fooyin::Gui" for configuration "Release"
set_property(TARGET Fooyin::Gui APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(Fooyin::Gui PROPERTIES
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/lib/fooyin/libfooyin_gui.so.0.0.0"
  IMPORTED_SONAME_RELEASE "libfooyin_gui.so.0.0.0"
  )

list(APPEND _cmake_import_check_targets Fooyin::Gui )
list(APPEND _cmake_import_check_files_for_Fooyin::Gui "${_IMPORT_PREFIX}/lib/fooyin/libfooyin_gui.so.0.0.0" )

# Commands beyond this point should not need to know the version.
set(CMAKE_IMPORT_FILE_VERSION)
