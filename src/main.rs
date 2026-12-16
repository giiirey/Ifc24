#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() == 3 && args[1] == "--ifc-self-test" {
        match ifctauri_lib::ifc_self_test(&args[2]) {
            Ok(summary) => println!("{summary}"),
            Err(error) => {
                eprintln!("IFC self-test failed: {error}");
                std::process::exit(1);
            }
        }
        return;
    }

    ifctauri_lib::run();
}
