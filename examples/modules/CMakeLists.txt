opendaq_set_cmake_folder_context(TARGET_FOLDER_NAME)

if (MSVC)
    add_compile_options(/wd4100)

    # loss of data / precision, unsigned <--> signed
    #
    # 'argument' : conversion from 'type1' to 'type2', possible loss of data
    # https://learn.microsoft.com/en-us/cpp/error-messages/compiler-warnings/compiler-warning-level-2-c4244
    add_compile_options(/wd4244)

    # 'var' : conversion from 'size_t' to 'type', possible loss of data
    # https://learn.microsoft.com/en-us/cpp/error-messages/compiler-warnings/compiler-warning-level-3-c4267
    add_compile_options(/wd4267)
endif()

if (POLICY CMP0077)
    cmake_policy(SET CMP0077 NEW)
endif()

if (DAQMODULES_LICENSING_MODULE AND NOT APPLE)
	message(STATUS "    - Reference licensing implementation module")
	set(LICENSING_MODULE_REQUIREMENTS_MET ON)
	if(LINUX)
		find_package(PkgConfig QUIET)
		if(NOT PKGCONFIG_FOUND)
			message("Cannot build licensing example, PkgConfig not found!")
			set(LICENSING_MODULE_REQUIREMENTS_MET OFF)
		else()
			pkg_check_modules(GPGME QUIET gpgme)
			if(NOT GPGME_FOUND)
				message("Cannot build licensing example, GPGme not found!")
				set(LICENSING_MODULE_REQUIREMENTS_MET OFF)
			endif()
		endif()
	endif()
	if(LICENSING_MODULE_REQUIREMENTS_MET)
		add_subdirectory(licensing_module)
	endif()
endif()

if (DAQSIMULATOR_ENABLE_SIMULATOR_APP)
    message(NOTICE "Enable simulator support in reference device module.")
    add_compile_definitions(DAQMODULES_REF_DEVICE_MODULE_SIMULATOR_ENABLED)
endif()

# The MultiReader2 block base the reader blocks of ref_fb_module and the CSV recorder share
if (DAQMODULES_REF_FB_MODULE OR DAQMODULES_BASIC_CSV_RECORDER_MODULE)
    add_subdirectory(reader_fb_base)
endif()

if (DAQMODULES_EMPTY_MODULE)
    message(STATUS "Empty module")
    set(EMPTY_MODULE_ENABLE_TESTS ${OPENDAQ_ENABLE_TESTS} CACHE BOOL "")
    add_subdirectory(empty_module)
endif()

if (DAQMODULES_REF_DEVICE_MODULE)
    message(STATUS "Reference device module")
    add_subdirectory(ref_device_module)
endif()

if (DAQMODULES_REF_FB_MODULE)
    message(STATUS "Reference function block module")
    set(DAQMODULES_REF_FB_MODULE_ENABLE_TESTS ${OPENDAQ_ENABLE_TESTS} CACHE BOOL "")
    add_subdirectory(ref_fb_module)
endif()

if (DAQMODULES_SIMULATOR_DEVICE_MODULE)
    message(STATUS "Simulator device module")
    add_subdirectory(simulator_device_module)
endif()

if (DAQMODULES_CREDENTIAL_DEMO_MODULE)
    message(STATUS "Credential demo module")
    add_subdirectory(credential_demo_module)
endif()

if (DAQMODULES_AUDIO_DEVICE_MODULE)
    message(STATUS "Audio device module")
    add_subdirectory(audio_device_module)
endif()

if (DAQMODULES_BASIC_CSV_RECORDER_MODULE)
    message(STATUS "Basic CSV recorder module")
    add_subdirectory(basic_csv_recorder_module)
endif()

if (DAQMODULES_PARQUET_RECORDER_MODULE)
    message(STATUS "Parquet recorder module")
    if (CMAKE_VERSION VERSION_LESS "4.0.0")
        message(FATAL_ERROR "Parquet recorder module requires CMake 4.0.0 or higher.")
    endif()
    add_subdirectory(parquet_recorder_module)
endif()
