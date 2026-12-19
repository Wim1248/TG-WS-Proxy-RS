use std::{env, path::PathBuf, process::Command};

fn main() {
    for file in ["tray.c", "tray.rc", "tray.ico", "tray.manifest"] {
        println!("cargo:rerun-if-changed={file}");
    }
    println!("cargo:rerun-if-env-changed=WINDRES");
    let obj = PathBuf::from(env::var_os("OUT_DIR").unwrap()).join("tray.o");
    let windres = env::var_os("WINDRES").unwrap_or_else(|| "windres".into());
    let result = Command::new(windres)
        .args(["tray.rc", "-O", "coff", "-o"])
        .arg(&obj)
        .status()
        .expect("Install MinGW-w64 binutils or set WINDRES");
    assert!(result.success(), "Failed to compile Windows resources");
    println!("cargo:rustc-link-arg-bin=TgWsTray={}", obj.display());
    cc::Build::new().file("tray.c").flag("-std=gnu11").compile("tray");
    for lib in ["user32", "gdi32", "shell32", "advapi32", "comctl32", "bcrypt"] {
        println!("cargo:rustc-link-lib={lib}");
    }
}
