fn main() {
    println!("cargo:rerun-if-changed=src/main.cpp");
    println!("cargo:rerun-if-changed=include");
    cc::Build::new()
        .cpp(true)
        .std("c++17")
        .pic(true)
        .include("include")
        .flag("-fvisibility=hidden")
        .flag("-fvisibility-inlines-hidden")
        .flag_if_supported("-fno-gnu-unique")
        .file("src/main.cpp")
        .compile("explosion_illumination_cpp");
}
