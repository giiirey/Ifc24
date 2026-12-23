use std::env;
use std::fs;
use std::path::{Path, PathBuf};

fn has_ifcopenshell_config(root: &Path) -> bool {
    [
        root.join("lib/cmake/IfcOpenShell/IfcOpenShellConfig.cmake"),
        root.join("lib64/cmake/IfcOpenShell/IfcOpenShellConfig.cmake"),
        root.join("share/cmake/IfcOpenShell/IfcOpenShellConfig.cmake"),
    ]
    .iter()
    .any(|path| path.is_file())
}

fn normalize_root(root: PathBuf) -> PathBuf {
    // A conda prefix on Windows keeps headers and libraries under Library/.
    if !has_ifcopenshell_config(&root) {
        let library_root = root.join("Library");
        if has_ifcopenshell_config(&library_root) {
            return library_root;
        }
    }
    root
}

fn find_sdk_root() -> (Option<PathBuf>, bool) {
    if let Ok(value) = env::var("IFCOPENSHELL_ROOT") {
        let value = value.trim();
        if !value.is_empty() {
            let root = normalize_root(PathBuf::from(value));
            if !has_ifcopenshell_config(&root) {
                panic!(
                    "IFCOPENSHELL_ROOT is set to {}, but IfcOpenShellConfig.cmake was not found \
                     under lib/cmake, lib64/cmake or share/cmake",
                    root.display()
                );
            }
            return (Some(root), true);
        }
    }

    let candidates: &[&str] = if cfg!(windows) {
        &[]
    } else {
        &["/usr/local", "/usr"]
    };

    for candidate in candidates {
        let root = PathBuf::from(candidate);
        if has_ifcopenshell_config(&root) {
            return (Some(root), false);
        }
    }

    (None, false)
}

fn copy_wrapper_runtime(source: &Path, target_dir: &Path) {
    if !source.is_file() {
        panic!(
            "Built IfcOpenShell wrapper library not found at {}",
            source.display()
        );
    }

    fs::create_dir_all(target_dir).unwrap_or_else(|e| {
        panic!(
            "Failed to create target profile directory {}: {e}",
            target_dir.display()
        )
    });

    let file_name = source.file_name().unwrap();
    let destination = target_dir.join(file_name);
    fs::copy(source, &destination).unwrap_or_else(|e| {
        panic!(
            "Failed to copy wrapper library {} to {}: {e}",
            source.display(),
            destination.display()
        )
    });
}

fn main() {
    // Embed the Tauri Windows manifest (Common Controls v6, DPI awareness) and
    // application resources such as the icon.
    tauri_build::build();

    let manifest_dir = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let out_dir = PathBuf::from(env::var("OUT_DIR").unwrap());
    let target_os = env::var("CARGO_CFG_TARGET_OS").unwrap_or_default();

    println!("cargo:rerun-if-changed=src/bindings/");
    println!("cargo:rerun-if-changed=cmake/CMakeLists.txt");
    println!("cargo:rerun-if-env-changed=IFCOPENSHELL_ROOT");

    let (sdk_root, required) = find_sdk_root();
    let use_stub = sdk_root.is_none();

    let mut cmake = cmake::Config::new(manifest_dir.join("cmake"));
    cmake.define("IFC_WRAPPER_STUB", if use_stub { "ON" } else { "OFF" });

    if let Some(root) = &sdk_root {
        cmake.define("IFCOPENSHELL_ROOT", root);
        cmake.define("CMAKE_PREFIX_PATH", root);
    }

    let install_dir = cmake.build();

    let (library_path, import_library_path, runtime_library_path) = if target_os == "windows" {
        (
            install_dir.join("bin/ifc_wrapper.dll"),
            Some(install_dir.join("lib/ifc_wrapper.lib")),
            install_dir.join("bin/ifc_wrapper.dll"),
        )
    } else if target_os == "macos" {
        (
            install_dir.join("lib/libifc_wrapper.dylib"),
            None,
            install_dir.join("lib/libifc_wrapper.dylib"),
        )
    } else {
        (
            install_dir.join("lib/libifc_wrapper.so"),
            None,
            install_dir.join("lib/libifc_wrapper.so"),
        )
    };

    if !required && use_stub {
        println!("cargo:warning=IfcOpenShell SDK not found; building stub wrapper");
    }

    let link_dir = if let Some(import_library) = &import_library_path {
        import_library
            .parent()
            .expect("import library must have a parent directory")
            .to_path_buf()
    } else {
        library_path
            .parent()
            .expect("wrapper library must have a parent directory")
            .to_path_buf()
    };

    println!("cargo:rustc-link-search=native={}", link_dir.display());
    println!("cargo:rustc-link-lib=dylib=ifc_wrapper");

    if target_os == "linux" {
        // DT_RPATH (not RUNPATH) ensures the bundled libraries win over
        // LD_LIBRARY_PATH set by AppRun in the AppImage.
        println!(
            "cargo:rustc-link-arg-bin=ifctauri=-Wl,--disable-new-dtags,-rpath,$ORIGIN:$ORIGIN/../lib/ifc24"
        );
    } else if target_os == "macos" {
        println!(
            "cargo:rustc-link-arg-bin=ifctauri=-Wl,-rpath,@executable_path/../lib/ifc24"
        );
    }

    // The binary loads the wrapper from the same directory as the executable
    // (development build, Windows ZIP) or from ../lib/ifc24 (Linux packages).
    let profile_dir = out_dir
        .ancestors()
        .find(|path| path.file_name().is_some_and(|name| name == "build"))
        .and_then(Path::parent)
        .map(Path::to_path_buf);
    if let Some(profile_dir) = profile_dir {
        copy_wrapper_runtime(&runtime_library_path, &profile_dir);
    } else {
        panic!(
            "Unable to locate Cargo profile directory from OUT_DIR {}",
            out_dir.display()
        );
    }

    bindgen::Builder::default()
        .header(manifest_dir.join("src/bindings/ifc_openshell.h").to_string_lossy())
        .generate()
        .expect("Unable to generate bindings")
        .write_to_file(out_dir.join("bindings.rs"))
        .expect("Unable to write bindings");
}
