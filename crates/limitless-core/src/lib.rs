//! Core research library for Limitless Prototype.
//!
//! This crate hosts experiments in data representation, exact reconstruction,
//! addressing, and storage efficiency. It makes no claim of infinite capacity;
//! every prototype must document assumptions and measure its real resource costs.

pub mod lpenc;

/// Current research implementation version.
pub const VERSION: &str = env!("CARGO_PKG_VERSION");

/// Describes guarantees a prototype is expected to report.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct PrototypeGuarantees {
    /// Whether reconstruction reproduces every input byte exactly.
    pub lossless: bool,
    /// Whether the prototype accepts arbitrary byte sequences.
    pub arbitrary_bytes: bool,
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn exposes_package_version() {
        assert_eq!(VERSION, "0.1.0");
    }
}
