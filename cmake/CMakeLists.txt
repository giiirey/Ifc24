cmake_minimum_required(VERSION 3.20)
project(ifc_wrapper LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(IFC_WRAPPER_STUB "Build the wrapper without IfcOpenShell" OFF)

if(NOT IFC_WRAPPER_STUB)
    if(NOT IFCOPENSHELL_ROOT)
        if(DEFINED ENV{IFCOPENSHELL_ROOT})
            set(IFCOPENSHELL_ROOT "$ENV{IFCOPENSHELL_ROOT}")
        else()
            set(IFCOPENSHELL_ROOT "/usr/local")
        endif()
    endif()

    # System OpenCASCADE builds can reference VTK targets from their CMake
    # config (conda's *novtk* variant does not). The wrapper does not use VTK,
    # so provide empty targets only to let OpenCASCADEConfig.cmake load.
    foreach(_vtk_target IN ITEMS
        CommonCore FiltersGeneral ImagingCore InteractionStyle IOImage
        RenderingCore RenderingFreeType RenderingGL2PSOpenGL2 RenderingOpenGL2
    )
        if(NOT TARGET VTK::${_vtk_target})
            add_library(VTK::${_vtk_target} INTERFACE IMPORTED)
        endif()
    endforeach()

    find_file(IFCOPENSHELL_CONFIG_FILE
        NAMES IfcOpenShellConfig.cmake
        PATHS
            "${IFCOPENSHELL_ROOT}/lib/cmake/IfcOpenShell"
            "${IFCOPENSHELL_ROOT}/lib64/cmake/IfcOpenShell"
            "${IFCOPENSHELL_ROOT}/share/cmake/IfcOpenShell"
        NO_DEFAULT_PATH
    )
    if(NOT IFCOPENSHELL_CONFIG_FILE)
        message(FATAL_ERROR "IfcOpenShellConfig.cmake not found under ${IFCOPENSHELL_ROOT}")
    endif()

    # conda-forge's IfcOpenShell CMake config forces static Boost libraries
    # even though its own packages only ship shared Boost, and it requests the
    # removed Boost.System component with Boost >= 1.90. Patch a build-local
    # copy of the config to use the shared Boost libraries that are actually
    # installed in the conda environment.
    get_filename_component(_ifc_cmake_dir "${IFCOPENSHELL_CONFIG_FILE}" DIRECTORY)
    string(REPLACE "\\" "/" _ifc_cmake_dir "${_ifc_cmake_dir}")
    set(_ifc_targets_file "${_ifc_cmake_dir}/IfcOpenShellTargets.cmake")
    file(READ "${IFCOPENSHELL_CONFIG_FILE}" _ifc_config)
    string(REPLACE "\r\n" "\n" _ifc_config "${_ifc_config}")
    string(REPLACE "set(Boost_USE_STATIC_LIBS ON)" "set(Boost_USE_STATIC_LIBS OFF)" _ifc_config "${_ifc_config}")
    string(REPLACE "\n    system\n" "\n" _ifc_config "${_ifc_config}")
    # The conda libxml2-devel package ships headers and libraries but no CMake
    # config, so fall back to CMake's FindLibXml2 module instead of CONFIG mode.
    string(REPLACE "find_dependency(LibXml2 CONFIG)" "find_package(LibXml2 REQUIRED MODULE)" _ifc_config "${_ifc_config}")
    string(REPLACE "find_dependency(LibXml2)" "find_package(LibXml2 REQUIRED MODULE)" _ifc_config "${_ifc_config}")
    set(_ifc_targets_include "include(\"${_ifc_targets_file}\")")
    string(REPLACE [=[include("${CMAKE_CURRENT_LIST_DIR}/IfcOpenShellTargets.cmake")]=]
        "${_ifc_targets_include}" _ifc_config "${_ifc_config}")
    string(REPLACE "\\" "/" _ifc_root_cmake "${IFCOPENSHELL_ROOT}")
    set(_ifc_prefix_set "set(PACKAGE_PREFIX_DIR \"${_ifc_root_cmake}\")")
    string(REPLACE [=[get_filename_component(PACKAGE_PREFIX_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../" ABSOLUTE)]=]
        "${_ifc_prefix_set}" _ifc_config "${_ifc_config}")

    set(_ifc_patched_dir "${CMAKE_CURRENT_BINARY_DIR}/ifcopenshell_cmake")
    file(MAKE_DIRECTORY "${_ifc_patched_dir}")
    file(WRITE "${_ifc_patched_dir}/IfcOpenShellConfig.cmake" "${_ifc_config}")

    find_package(IfcOpenShell CONFIG REQUIRED PATHS "${_ifc_patched_dir}" NO_DEFAULT_PATH)

    # The conda-forge IfcOpenShell CMake package embeds the feedstock build
    # paths into IfcOpenShell::OpenCASCADE_INTERFACE. Replace them with the
    # actual prefix of the conda environment used for this build.
    if(TARGET IfcOpenShell::OpenCASCADE_INTERFACE)
        set_target_properties(IfcOpenShell::OpenCASCADE_INTERFACE PROPERTIES
            INTERFACE_INCLUDE_DIRECTORIES "${IFCOPENSHELL_ROOT}/include/opencascade"
            INTERFACE_LINK_DIRECTORIES "${IFCOPENSHELL_ROOT}/lib"
        )
    endif()
endif()

add_library(ifc_wrapper SHARED
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/bindings/ifc_openshell.cpp"
)

target_include_directories(ifc_wrapper PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/bindings"
)

if(MSVC)
    # The cmake crate overrides CMAKE_CXX_FLAGS, so add exception handling explicitly.
    target_compile_options(ifc_wrapper PRIVATE /EHsc)
endif()

if(IFC_WRAPPER_STUB)
    target_compile_definitions(ifc_wrapper PRIVATE IFC_OPENSHELL_STUB)
else()
    target_include_directories(ifc_wrapper PRIVATE
        "${IFCOPENSHELL_ROOT}/include"
        "${IFCOPENSHELL_ROOT}/include/opencascade"
    )
    target_compile_definitions(ifc_wrapper PRIVATE IFC_OPENSHELL_AVAILABLE)
    target_link_libraries(ifc_wrapper PRIVATE
        IfcOpenShell::IfcGeom
        IfcOpenShell::geometry_kernel_opencascade
    )
endif()

set_target_properties(ifc_wrapper PROPERTIES
    CXX_VISIBILITY_PRESET default
    VISIBILITY_INLINES_HIDDEN OFF
    # MSVC does not export symbols from a DLL without dllexport or this flag.
    WINDOWS_EXPORT_ALL_SYMBOLS ON
)

if(UNIX AND NOT APPLE AND NOT IFC_WRAPPER_STUB)
    set_target_properties(ifc_wrapper PROPERTIES
        BUILD_RPATH "$ORIGIN:${IFCOPENSHELL_ROOT}/lib"
        INSTALL_RPATH "$ORIGIN:${IFCOPENSHELL_ROOT}/lib"
    )
    target_link_options(ifc_wrapper PRIVATE "LINKER:--disable-new-dtags")
endif()

install(TARGETS ifc_wrapper
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
)
