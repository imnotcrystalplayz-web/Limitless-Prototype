//! LPENC v0.1 encrypted raw-DP recovery container.
//!
//! The caller supplies a 256-bit key obtained from LP's key-management
//! service. This crate deliberately does not generate, persist, or manage
//! long-lived keys itself.

use aes_gcm::{
    aead::{Aead, KeyInit, Payload},
    Aes256Gcm, Nonce,
};
use std::{error::Error, fmt};

const MAGIC: &[u8; 8] = b"LPENC\0\r\n";
const VERSION: u16 = 1;
const NONCE_LEN: usize = 12;
const TAG_LEN: usize = 16;
const FIXED_HEADER_LEN: usize = 8 + 2 + 2 + 2 + NONCE_LEN + 8;

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum LpencError {
    InvalidKey,
    RandomnessUnavailable,
    InvalidMagic,
    UnsupportedVersion(u16),
    InvalidHeader,
    InvalidIdentifier,
    InvalidKeyId,
    InvalidLength,
    AuthenticationFailed,
    EncryptionFailed,
}

impl fmt::Display for LpencError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::InvalidKey => write!(f, "LPENC requires a 256-bit key"),
            Self::RandomnessUnavailable => write!(f, "secure randomness is unavailable"),
            Self::InvalidMagic => write!(f, "not an LPENC file"),
            Self::UnsupportedVersion(v) => write!(f, "unsupported LPENC version: {v}"),
            Self::InvalidHeader => write!(f, "invalid LPENC header"),
            Self::InvalidIdentifier => write!(f, "invalid DP identifier"),
            Self::InvalidKeyId => write!(f, "invalid LP key identifier"),
            Self::InvalidLength => write!(f, "invalid LPENC payload length"),
            Self::AuthenticationFailed => write!(f, "LPENC authentication failed"),
            Self::EncryptionFailed => write!(f, "LPENC encryption failed"),
        }
    }
}

impl Error for LpencError {}

/// Public metadata parsed from an LPENC file. It does not expose plaintext.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct LpencMetadata {
    pub version: u16,
    pub dp_identifier: String,
    pub key_id: String,
}

/// Plaintext returned only after successful authenticated decryption.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct DecryptedDp {
    pub dp_identifier: String,
    pub key_id: String,
    pub raw_dp_code: Vec<u8>,
}

/// Encrypt complete raw DP bytes into an LPENC v0.1 binary container.
///
/// The key must come from LP's key-management system. A fresh cryptographically
/// secure 96-bit nonce is generated for every file. The complete header and
/// identifiers are authenticated as AES-256-GCM associated data.
pub fn encrypt(
    dp_identifier: &str,
    key_id: &str,
    raw_dp_code: &[u8],
    key: &[u8; 32],
) -> Result<Vec<u8>, LpencError> {
    if dp_identifier.is_empty() || dp_identifier.len() > u16::MAX as usize {
        return Err(LpencError::InvalidIdentifier);
    }
    if key_id.is_empty() || key_id.len() > u16::MAX as usize {
        return Err(LpencError::InvalidKeyId);
    }

    let cipher = Aes256Gcm::new_from_slice(key).map_err(|_| LpencError::InvalidKey)?;
    let mut nonce_bytes = [0u8; NONCE_LEN];
    getrandom::getrandom(&mut nonce_bytes).map_err(|_| LpencError::RandomnessUnavailable)?;

    let ciphertext_len = raw_dp_code.len().checked_add(TAG_LEN).ok_or(LpencError::InvalidLength)?;
    let ciphertext_len_u64 = u64::try_from(ciphertext_len).map_err(|_| LpencError::InvalidLength)?;

    let mut aad = Vec::with_capacity(FIXED_HEADER_LEN + dp_identifier.len() + key_id.len());
    aad.extend_from_slice(MAGIC);
    aad.extend_from_slice(&VERSION.to_le_bytes());
    aad.extend_from_slice(&(dp_identifier.len() as u16).to_le_bytes());
    aad.extend_from_slice(&(key_id.len() as u16).to_le_bytes());
    aad.extend_from_slice(&nonce_bytes);
    aad.extend_from_slice(&ciphertext_len_u64.to_le_bytes());
    aad.extend_from_slice(dp_identifier.as_bytes());
    aad.extend_from_slice(key_id.as_bytes());

    let ciphertext = cipher
        .encrypt(Nonce::from_slice(&nonce_bytes), Payload { msg: raw_dp_code, aad: &aad })
        .map_err(|_| LpencError::EncryptionFailed)?;

    let mut file = aad;
    file.extend_from_slice(&ciphertext);
    Ok(file)
}

/// Read public metadata without decrypting the DP payload.
pub fn inspect(file: &[u8]) -> Result<LpencMetadata, LpencError> {
    let parsed = parse_header(file)?;
    Ok(LpencMetadata {
        version: VERSION,
        dp_identifier: parsed.dp_identifier,
        key_id: parsed.key_id,
    })
}

/// Authenticate and decrypt an LPENC file using its LP-managed 256-bit key.
pub fn decrypt(file: &[u8], key: &[u8; 32]) -> Result<DecryptedDp, LpencError> {
    let parsed = parse_header(file)?;
    let cipher = Aes256Gcm::new_from_slice(key).map_err(|_| LpencError::InvalidKey)?;
    let plaintext = cipher
        .decrypt(
            Nonce::from_slice(&parsed.nonce),
            Payload { msg: &file[parsed.payload_offset..], aad: &file[..parsed.payload_offset] },
        )
        .map_err(|_| LpencError::AuthenticationFailed)?;

    Ok(DecryptedDp {
        dp_identifier: parsed.dp_identifier,
        key_id: parsed.key_id,
        raw_dp_code: plaintext,
    })
}

struct ParsedHeader {
    dp_identifier: String,
    key_id: String,
    nonce: [u8; NONCE_LEN],
    payload_offset: usize,
}

fn parse_header(file: &[u8]) -> Result<ParsedHeader, LpencError> {
    if file.len() < FIXED_HEADER_LEN {
        return Err(LpencError::InvalidHeader);
    }
    if &file[..8] != MAGIC {
        return Err(LpencError::InvalidMagic);
    }

    let version = u16::from_le_bytes([file[8], file[9]]);
    if version != VERSION {
        return Err(LpencError::UnsupportedVersion(version));
    }

    let dp_len = u16::from_le_bytes([file[10], file[11]]) as usize;
    let key_id_len = u16::from_le_bytes([file[12], file[13]]) as usize;
    let nonce_start = 14;
    let nonce_end = nonce_start + NONCE_LEN;
    let ciphertext_len_start = nonce_end;
    let ciphertext_len_end = ciphertext_len_start + 8;
    let ciphertext_len = u64::from_le_bytes(
        file[ciphertext_len_start..ciphertext_len_end]
            .try_into()
            .map_err(|_| LpencError::InvalidHeader)?,
    );
    let payload_offset = FIXED_HEADER_LEN
        .checked_add(dp_len)
        .and_then(|n| n.checked_add(key_id_len))
        .ok_or(LpencError::InvalidLength)?;
    let ciphertext_len = usize::try_from(ciphertext_len).map_err(|_| LpencError::InvalidLength)?;
    if ciphertext_len < TAG_LEN || payload_offset.checked_add(ciphertext_len) != Some(file.len()) {
        return Err(LpencError::InvalidLength);
    }

    let dp_end = FIXED_HEADER_LEN + dp_len;
    let key_end = dp_end + key_id_len;
    let dp_identifier = std::str::from_utf8(&file[FIXED_HEADER_LEN..dp_end])
        .map_err(|_| LpencError::InvalidIdentifier)?.to_owned();
    let key_id = std::str::from_utf8(&file[dp_end..key_end])
        .map_err(|_| LpencError::InvalidKeyId)?.to_owned();
    if dp_identifier.is_empty() {
        return Err(LpencError::InvalidIdentifier);
    }
    if key_id.is_empty() {
        return Err(LpencError::InvalidKeyId);
    }

    let mut nonce = [0u8; NONCE_LEN];
    nonce.copy_from_slice(&file[nonce_start..nonce_end]);
    Ok(ParsedHeader { dp_identifier, key_id, nonce, payload_offset })
}

#[cfg(test)]
mod tests {
    use super::*;

    const KEY: [u8; 32] = [7; 32];

    #[test]
    fn round_trips_complete_raw_dp_bytes() {
        let raw = b"cdp:user.seed.final\0\xff\nraw-content";
        let file = encrypt("cdp:user.seed.final", "lp-key-2027-01", raw, &KEY).unwrap();
        let restored = decrypt(&file, &KEY).unwrap();
        assert_eq!(restored.dp_identifier, "cdp:user.seed.final");
        assert_eq!(restored.key_id, "lp-key-2027-01");
        assert_eq!(restored.raw_dp_code, raw);
    }

    #[test]
    fn detects_ciphertext_tampering() {
        let mut file = encrypt("cdp:test", "key-1", b"raw code", &KEY).unwrap();
        let last = file.len() - 1;
        file[last] ^= 0x01;
        assert_eq!(decrypt(&file, &KEY), Err(LpencError::AuthenticationFailed));
    }

    #[test]
    fn rejects_wrong_key() {
        let file = encrypt("cdp:test", "key-1", b"raw code", &KEY).unwrap();
        assert_eq!(decrypt(&file, &[8; 32]), Err(LpencError::AuthenticationFailed));
    }

    #[test]
    fn rejects_trailing_bytes() {
        let mut file = encrypt("cdp:test", "key-1", b"raw code", &KEY).unwrap();
        file.push(0);
        assert_eq!(decrypt(&file, &KEY), Err(LpencError::InvalidLength));
    }

    #[test]
    fn metadata_can_be_inspected_without_decryption() {
        let file = encrypt("cdp:test", "key-1", b"secret", &KEY).unwrap();
        let metadata = inspect(&file).unwrap();
        assert_eq!(metadata.dp_identifier, "cdp:test");
        assert_eq!(metadata.key_id, "key-1");
    }
}
