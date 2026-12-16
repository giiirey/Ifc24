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

    find_package(IfcOpenShell CONFIG REQUIRED)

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
