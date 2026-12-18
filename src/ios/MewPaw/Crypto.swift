import Foundation

/// Pure-Swift crypto for desktop-compatible sync: BLAKE2b, Argon2id,
/// ChaCha20/HChaCha20, Poly1305 and XChaCha20-Poly1305.
/// No dependencies; verified against the desktop test vectors in
/// CryptoTests. The vault is never part of a sync file.
enum MewCrypto {

    static func randomBytes(_ count: Int) -> [UInt8] {
        var generator = SystemRandomNumberGenerator()
        return (0..<count).map { _ in UInt8.random(in: 0...255, using: &generator) }
    }

    static func hex(_ bytes: [UInt8]) -> String {
        bytes.map { String(format: "%02x", $0) }.joined()
    }

    static func constantTimeEqual(_ a: [UInt8], _ b: [UInt8]) -> Bool {
        guard a.count == b.count else { return false }
        var diff: UInt8 = 0
        for i in a.indices { diff |= a[i] ^ b[i] }
        return diff == 0
    }

    // MARK: - BLAKE2b (variable output, unkeyed)

    private static let blakeIV: [UInt64] = [
        0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b, 0xa54ff53a5f1d36f1,
        0x510e527fade682d1, 0x9b05688c2b3e6c1f, 0x1f83d9abfb41bd6b, 0x5be0cd19137e2179
    ]
    private static let sigma: [[Int]] = [
        [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15],
        [14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3],
        [11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4],
        [7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8],
        [9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13],
        [2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9],
        [12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11],
        [13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10],
        [6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5],
        [10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0],
        [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15],
        [14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3]
    ]

    private static func load64(_ bytes: [UInt8], _ offset: Int) -> UInt64 {
        var value: UInt64 = 0
        for i in 0..<8 { value |= UInt64(bytes[offset + i]) << UInt64(8 * i) }
        return value
    }

    private static func store64(_ value: UInt64, into bytes: inout [UInt8], at offset: Int) {
        for i in 0..<8 { bytes[offset + i] = UInt8((value >> UInt64(8 * i)) & 0xff) }
    }

    private static func rotr64(_ x: UInt64, _ n: UInt64) -> UInt64 {
        (x >> n) | (x << (64 - n))
    }

    static func blake2b(_ input: [UInt8], outputLength: Int) -> [UInt8] {
        precondition((1...64).contains(outputLength))
        var h = blakeIV
        h[0] ^= 0x0101_0000 ^ UInt64(outputLength) // keylen 0, fanout 1, depth 1
        var offset = 0
        var counter: UInt64 = 0
        // All but the final block.
        while input.count - offset > 128 {
            counter &+= 128
            blakeCompress(&h, Array(input[offset..<(offset + 128)]), counter, false)
            offset += 128
        }
        let remaining = input.count - offset
        var block = [UInt8](repeating: 0, count: 128)
        for i in 0..<remaining { block[i] = input[offset + i] }
        counter &+= UInt64(remaining)
        blakeCompress(&h, block, counter, true)
        var full = [UInt8](repeating: 0, count: 64)
        for i in 0..<8 { store64(h[i], into: &full, at: i * 8) }
        return Array(full[0..<outputLength])
    }

    private static func blakeCompress(_ h: inout [UInt64], _ block: [UInt8],
                                      _ counter: UInt64, _ last: Bool) {
        var m = [UInt64](repeating: 0, count: 16)
        for i in 0..<16 { m[i] = load64(block, i * 8) }
        var v = h + blakeIV
        v[12] ^= counter
        if last { v[14] = ~v[14] }
        func g(_ a: Int, _ b: Int, _ c: Int, _ d: Int, _ x: UInt64, _ y: UInt64) {
            v[a] = v[a] &+ v[b] &+ x
            v[d] = rotr64(v[d] ^ v[a], 32)
            v[c] = v[c] &+ v[d]
            v[b] = rotr64(v[b] ^ v[c], 24)
            v[a] = v[a] &+ v[b] &+ y
            v[d] = rotr64(v[d] ^ v[a], 16)
            v[c] = v[c] &+ v[d]
            v[b] = rotr64(v[b] ^ v[c], 63)
        }
        for round in 0..<12 {
            let s = sigma[round]
            g(0, 4, 8, 12, m[s[0]], m[s[1]])
            g(1, 5, 9, 13, m[s[2]], m[s[3]])
            g(2, 6, 10, 14, m[s[4]], m[s[5]])
            g(3, 7, 11, 15, m[s[6]], m[s[7]])
            g(0, 5, 10, 15, m[s[8]], m[s[9]])
            g(1, 6, 11, 12, m[s[10]], m[s[11]])
            g(2, 7, 8, 13, m[s[12]], m[s[13]])
            g(3, 4, 9, 14, m[s[14]], m[s[15]])
        }
        for i in 0..<8 { h[i] ^= v[i] ^ v[i + 8] }
    }

    /// Argon2 variable-length hash H'.
    private static func blakeLong(_ input: [UInt8], _ outputLength: Int) -> [UInt8] {
        var lengthBytes = [UInt8](repeating: 0, count: 4)
        for i in 0..<4 { lengthBytes[i] = UInt8((UInt32(outputLength) >> UInt32(8 * i)) & 0xff) }
        if outputLength <= 64 {
            return blake2b(lengthBytes + input, outputLength: outputLength)
        }
        let rounds = (outputLength + 31) / 32 - 2
        var value = blake2b(lengthBytes + input, outputLength: 64)
        var out = Array(value[0..<32])
        for _ in stride(from: 2, through: rounds, by: 1) {
            value = blake2b(value, outputLength: 64)
            out += value[0..<32]
        }
        out += blake2b(value, outputLength: outputLength - 32 * rounds)
        return out
    }

    // MARK: - Argon2id (lanes 1, version 0x13, type 2)

    static func argon2id(password: [UInt8], salt: [UInt8], ops: Int,
                         memoryKiB: Int, outputLength: Int = 32) -> [UInt8] {
        func le32(_ value: Int) -> [UInt8] {
            (0..<4).map { UInt8((UInt32(value) >> UInt32(8 * $0)) & 0xff) }
        }
        var h0Input: [UInt8] = []
        h0Input += le32(1) + le32(outputLength) + le32(memoryKiB) + le32(ops)
        h0Input += le32(0x13) + le32(2)
        h0Input += le32(password.count) + password
        h0Input += le32(salt.count) + salt
        h0Input += le32(0) + le32(0)
        let h0 = blake2b(h0Input, outputLength: 64)

        let segmentLength = max(4, memoryKiB / 4)
        let totalBlocks = segmentLength * 4
        var memory = [UInt64](repeating: 0, count: totalBlocks * 128)
        for blockIndex in 0...1 {
            let bytes = blakeLong(h0 + le32(blockIndex) + le32(0), 1024)
            for word in 0..<128 {
                memory[blockIndex * 128 + word] = load64(bytes, word * 8)
            }
        }

        let zeroBlock = [UInt64](repeating: 0, count: 128)
        for pass in 0..<ops {
            for slice in 0..<4 {
                let dataIndependent = pass == 0 && slice < 2
                let startingIndex = (pass == 0 && slice == 0) ? 2 : 0
                var inputBlock = [UInt64](repeating: 0, count: 128)
                var addressBlock = [UInt64](repeating: 0, count: 128)
                var counter: UInt64 = 0
                if dataIndependent {
                    inputBlock[0] = UInt64(pass)
                    inputBlock[1] = 0
                    inputBlock[2] = UInt64(slice)
                    inputBlock[3] = UInt64(totalBlocks)
                    inputBlock[4] = UInt64(ops)
                    inputBlock[5] = 2
                }
                for index in startingIndex..<segmentLength {
                    let current = slice * segmentLength + index
                    let previous = current == 0 ? totalBlocks - 1 : current - 1
                    let pseudo: UInt64
                    if dataIndependent {
                        if index % 128 == 0 || index == startingIndex {
                            counter &+= 1
                            inputBlock[6] = counter
                            let tmp = compress(zeroBlock, inputBlock, old: nil)
                            addressBlock = compress(zeroBlock, tmp, old: nil)
                        }
                        pseudo = addressBlock[index % 128]
                    } else {
                        pseudo = memory[previous * 128]
                    }
                    let j1 = UInt64(UInt32(truncatingIfNeeded: pseudo))
                    let referenceArea: Int
                    if pass == 0 {
                        referenceArea = slice == 0 ? index - 1 : slice * segmentLength + index - 1
                    } else {
                        referenceArea = 3 * segmentLength + index - 1
                    }
                    var relative = (j1 &* j1) >> 32
                    relative = UInt64(referenceArea) - 1
                        - ((UInt64(referenceArea) &* relative) >> 32)
                    var startPosition = 0
                    if pass > 0 {
                        startPosition = slice == 3 ? 0 : (slice + 1) * segmentLength
                    }
                    let reference = (startPosition + Int(relative)) % totalBlocks
                    let prevBlock = Array(memory[(previous * 128)..<(previous * 128 + 128)])
                    let refBlock = Array(memory[(reference * 128)..<(reference * 128 + 128)])
                    let oldBlock: [UInt64]? = pass > 0
                        ? Array(memory[(current * 128)..<(current * 128 + 128)]) : nil
                    let filled = compress(prevBlock, refBlock, old: oldBlock)
                    for word in 0..<128 {
                        memory[current * 128 + word] = filled[word]
                    }
                }
            }
        }
        var finalBytes = [UInt8](repeating: 0, count: 1024)
        let last = (totalBlocks - 1) * 128
        for word in 0..<128 { store64(memory[last + word], into: &finalBytes, at: word * 8) }
        return blakeLong(finalBytes, outputLength)
    }

    private static func compress(_ x: [UInt64], _ y: [UInt64],
                                 old: [UInt64]?) -> [UInt64] {
        var r = [UInt64](repeating: 0, count: 128)
        for i in 0..<128 { r[i] = x[i] ^ y[i] }
        var z = r
        // Blake2 round P over rows of 16, then columns.
        for row in 0..<8 {
            var v = Array(z[(row * 16)..<(row * 16 + 16)])
            permutation(&v)
            for i in 0..<16 { z[row * 16 + i] = v[i] }
        }
        for column in 0..<8 {
            var indices: [Int] = []
            for row in 0..<8 {
                indices.append(row * 16 + column * 2)
                indices.append(row * 16 + column * 2 + 1)
            }
            var v = indices.map { z[$0] }
            permutation(&v)
            for (position, index) in indices.enumerated() { z[index] = v[position] }
        }
        var out = [UInt64](repeating: 0, count: 128)
        for i in 0..<128 {
            out[i] = z[i] ^ r[i]
            if let old { out[i] ^= old[i] }
        }
        return out
    }

    private static func permutation(_ v: inout [UInt64]) {
        func f(_ a: UInt64, _ b: UInt64) -> UInt64 {
            a &+ b &+ 2 &* (a & 0xffff_ffff) &* (b & 0xffff_ffff)
        }
        func g(_ a: Int, _ b: Int, _ c: Int, _ d: Int) {
            v[a] = f(v[a], v[b]); v[d] = rotr64(v[d] ^ v[a], 32)
            v[c] = f(v[c], v[d]); v[b] = rotr64(v[b] ^ v[c], 24)
            v[a] = f(v[a], v[b]); v[d] = rotr64(v[d] ^ v[a], 16)
            v[c] = f(v[c], v[d]); v[b] = rotr64(v[b] ^ v[c], 63)
        }
        g(0, 4, 8, 12); g(1, 5, 9, 13); g(2, 6, 10, 14); g(3, 7, 11, 15)
        g(0, 5, 10, 15); g(1, 6, 11, 12); g(2, 7, 8, 13); g(3, 4, 9, 14)
    }

    // MARK: - ChaCha20 / HChaCha20

    private static func load32(_ bytes: [UInt8], _ offset: Int) -> UInt32 {
        var value: UInt32 = 0
        for i in 0..<4 { value |= UInt32(bytes[offset + i]) << UInt32(8 * i) }
        return value
    }

    private static func chachaRounds(_ state: inout [UInt32]) {
        func quarter(_ a: Int, _ b: Int, _ c: Int, _ d: Int) {
            state[a] = state[a] &+ state[b]
            state[d] = ((state[d] ^ state[a]) << 16) | ((state[d] ^ state[a]) >> 16)
            state[c] = state[c] &+ state[d]
            state[b] = ((state[b] ^ state[c]) << 12) | ((state[b] ^ state[c]) >> 20)
            state[a] = state[a] &+ state[b]
            state[d] = ((state[d] ^ state[a]) << 8) | ((state[d] ^ state[a]) >> 24)
            state[c] = state[c] &+ state[d]
            state[b] = ((state[b] ^ state[c]) << 7) | ((state[b] ^ state[c]) >> 25)
        }
        for _ in 0..<10 {
            quarter(0, 4, 8, 12); quarter(1, 5, 9, 13)
            quarter(2, 6, 10, 14); quarter(3, 7, 11, 15)
            quarter(0, 5, 10, 15); quarter(1, 6, 11, 12)
            quarter(2, 7, 8, 13); quarter(3, 4, 9, 14)
        }
    }

    private static let chachaConstants: [UInt8] = Array("expand 32-byte k".utf8)

    static func hchacha(key: [UInt8], nonce16: [UInt8]) -> [UInt8] {
        var state = [UInt32](repeating: 0, count: 16)
        for i in 0..<4 { state[i] = load32(chachaConstants, i * 4) }
        for i in 0..<8 { state[4 + i] = load32(key, i * 4) }
        for i in 0..<4 { state[12 + i] = load32(nonce16, i * 4) }
        chachaRounds(&state)
        var out: [UInt8] = []
        for index in [0, 1, 2, 3, 12, 13, 14, 15] {
            for i in 0..<4 { out.append(UInt8((state[index] >> UInt32(8 * i)) & 0xff)) }
        }
        return out
    }

    private static func chachaBlock(key: [UInt8], nonce12: [UInt8],
                                    counter: UInt32) -> [UInt8] {
        var state = [UInt32](repeating: 0, count: 16)
        for i in 0..<4 { state[i] = load32(chachaConstants, i * 4) }
        for i in 0..<8 { state[4 + i] = load32(key, i * 4) }
        state[12] = counter
        for i in 0..<3 { state[13 + i] = load32(nonce12, i * 4) }
        var working = state
        chachaRounds(&working)
        var out: [UInt8] = []
        for i in 0..<16 {
            let word = working[i] &+ state[i]
            for byte in 0..<4 { out.append(UInt8((word >> UInt32(8 * byte)) & 0xff)) }
        }
        return out
    }

    private static func chachaXOR(key: [UInt8], nonce12: [UInt8],
                                  counter: UInt32, data: [UInt8]) -> [UInt8] {
        var out: [UInt8] = []
        out.reserveCapacity(data.count)
        var blockCounter = counter
        var offset = 0
        while offset < data.count {
            let stream = chachaBlock(key: key, nonce12: nonce12, counter: blockCounter)
            blockCounter &+= 1
            let take = min(64, data.count - offset)
            for i in 0..<take { out.append(data[offset + i] ^ stream[i]) }
            offset += take
        }
        return out
    }

    // MARK: - Poly1305 (base-2^32 limbs, fold mod 2^130-5)

    /// Limbs are little-endian, each < 2^32, stored in UInt64.
    private static func polyMultiplyReduce(_ acc: [UInt64], _ r: [UInt64]) -> [UInt64] {
        var product = [UInt64](repeating: 0, count: acc.count + r.count)
        for i in acc.indices where acc[i] != 0 {
            var carry: UInt64 = 0
            for j in r.indices {
                let index = i + j
                let sum = product[index] + acc[i] * r[j] + carry
                product[index] = sum & 0xffff_ffff
                carry = sum >> 32
            }
            var index = i + r.count
            while carry != 0 {
                if index >= product.count { product.append(0) }
                let sum = product[index] + carry
                product[index] = sum & 0xffff_ffff
                carry = sum >> 32
                index += 1
            }
        }
        return polyReduce(product)
    }

    private static func polyReduce(_ valueIn: [UInt64]) -> [UInt64] {
        var value = valueIn
        // Fold everything above bit 130 back as *5 until it fits.
        while value.count > 5 || (value.count == 5 && value[4] > 3) {
            var high: [UInt64] = []
            // high = value >> 130 (4 limbs + 2 bits)
            for i in 4..<value.count {
                var limb = value[i] >> 2
                if i + 1 < value.count { limb |= (value[i + 1] & 3) << 30 }
                high.append(limb & 0xffff_ffff)
            }
            var low = Array(value.prefix(5))
            while low.count < 5 { low.append(0) }
            low[4] &= 3
            // value = low + high * 5
            var carry: UInt64 = 0
            var result = low
            for i in high.indices {
                while result.count <= i { result.append(0) }
                let sum = result[i] + high[i] * 5 + carry
                result[i] = sum & 0xffff_ffff
                carry = sum >> 32
            }
            var index = high.count
            while carry != 0 {
                while result.count <= index { result.append(0) }
                let sum = result[index] + carry
                result[index] = sum & 0xffff_ffff
                carry = sum >> 32
                index += 1
            }
            value = result
            while value.count > 1, let last = value.last, last == 0 { value.removeLast() }
        }
        while value.count < 5 { value.append(0) }
        // Subtract p = 2^130 - 5 once if value >= p.
        // p limbs: [0xfffffffb, 0xffffffff, 0xffffffff, 0xffffffff, 3]
        let p: [UInt64] = [0xffff_fffb, 0xffff_ffff, 0xffff_ffff, 0xffff_ffff, 3]
        var greaterOrEqual = true
        for i in stride(from: 4, through: 0, by: -1) {
            if value[i] != p[i] { greaterOrEqual = value[i] > p[i]; break }
        }
        if greaterOrEqual {
            var borrow: Int64 = 0
            for i in 0..<5 {
                var diff = Int64(value[i]) - Int64(p[i]) - borrow
                if diff < 0 { diff += Int64(1) << 32; borrow = 1 } else { borrow = 0 }
                value[i] = UInt64(diff)
            }
        }
        return value
    }

    static func poly1305(message: [UInt8], key: [UInt8]) -> [UInt8] {
        var rBytes = Array(key[0..<16])
        rBytes[3] &= 15; rBytes[7] &= 15; rBytes[11] &= 15; rBytes[15] &= 15
        rBytes[4] &= 252; rBytes[8] &= 252; rBytes[12] &= 252
        var r = [UInt64](repeating: 0, count: 4)
        for i in 0..<4 { r[i] = UInt64(load32(rBytes, i * 4)) }
        var acc = [UInt64](repeating: 0, count: 5)
        var offset = 0
        while offset < message.count {
            let take = min(16, message.count - offset)
            var block = Array(message[offset..<(offset + take)])
            block.append(1) // the 2^(8*len) bit
            while block.count < 20 { block.append(0) }
            var carry: UInt64 = 0
            for i in 0..<5 {
                let sum = acc[i] + UInt64(load32(block, i * 4)) + carry
                acc[i] = sum & 0xffff_ffff
                carry = sum >> 32
            }
            acc = polyMultiplyReduce(acc, r)
            offset += take
        }
        // tag = (acc + pad) mod 2^128
        var tag = [UInt8](repeating: 0, count: 16)
        var carry: UInt64 = 0
        for i in 0..<4 {
            let sum = acc[i] + UInt64(load32(key, 16 + i * 4)) + carry
            let limb = UInt32(truncatingIfNeeded: sum)
            for byte in 0..<4 {
                tag[i * 4 + byte] = UInt8((limb >> UInt32(8 * byte)) & 0xff)
            }
            carry = sum >> 32
        }
        return tag
    }

    // MARK: - XChaCha20-Poly1305 (IETF construction)

    static func xchachaSeal(key: [UInt8], nonce24: [UInt8],
                            plaintext: [UInt8], associatedData: [UInt8]) -> [UInt8] {
        let subkey = hchacha(key: key, nonce16: Array(nonce24[0..<16]))
        let nonce12 = [UInt8](repeating: 0, count: 4) + Array(nonce24[16..<24])
        let polyKey = Array(chachaBlock(key: subkey, nonce12: nonce12, counter: 0)[0..<32])
        let ciphertext = chachaXOR(key: subkey, nonce12: nonce12, counter: 1, data: plaintext)
        let tag = poly1305(message: macData(associatedData, ciphertext), key: polyKey)
        return ciphertext + tag
    }

    static func xchachaOpen(key: [UInt8], nonce24: [UInt8],
                            sealed: [UInt8], associatedData: [UInt8]) -> [UInt8]? {
        guard sealed.count >= 16 else { return nil }
        let ciphertext = Array(sealed[0..<(sealed.count - 16)])
        let tag = Array(sealed[(sealed.count - 16)...])
        let subkey = hchacha(key: key, nonce16: Array(nonce24[0..<16]))
        let nonce12 = [UInt8](repeating: 0, count: 4) + Array(nonce24[16..<24])
        let polyKey = Array(chachaBlock(key: subkey, nonce12: nonce12, counter: 0)[0..<32])
        let expected = poly1305(message: macData(associatedData, ciphertext), key: polyKey)
        guard constantTimeEqual(expected, tag) else { return nil }
        return chachaXOR(key: subkey, nonce12: nonce12, counter: 1, data: ciphertext)
    }

    private static func macData(_ ad: [UInt8], _ ciphertext: [UInt8]) -> [UInt8] {
        func pad(_ count: Int) -> [UInt8] {
            let remainder = count % 16
            return remainder == 0 ? [] : [UInt8](repeating: 0, count: 16 - remainder)
        }
        func le64(_ value: Int) -> [UInt8] {
            (0..<8).map { UInt8((UInt64(value) >> UInt64(8 * $0)) & 0xff) }
        }
        return ad + pad(ad.count) + ciphertext + pad(ciphertext.count)
            + le64(ad.count) + le64(ciphertext.count)
    }
}

/// Desktop-compatible sync file. The vault is never included.
enum SyncCrypto {
    static let associatedData = Array("mewpaw-sync-v1 vault-excluded".utf8)
    static let mobileOps = 2
    static let mobileMemoryBytes = 64 * 1024 * 1024

    enum SyncError: Error, Equatable {
        case passphraseTooShort
        case malformed
        case parametersRefused(String)
        case wrongPassphraseOrCorrupt
        case tooHeavy(String)

        var message: String {
            switch self {
            case .passphraseTooShort:
                return "Use a passphrase of at least 8 characters."
            case .malformed:
                return "That is not a MewPaw sync file."
            case .parametersRefused(let detail):
                return "Sync file refused: \(detail)"
            case .wrongPassphraseOrCorrupt:
                return "Wrong passphrase, or the sync file is damaged. Nothing was changed."
            case .tooHeavy(let detail):
                return "This sync file needs more memory than this device can safely use (\(detail)). Nothing was changed. Try exporting again from desktop, or import on a computer."
            }
        }
    }

    static func seal(library: Library, passphrase: String,
                     ops: Int = mobileOps,
                     memoryBytes: Int = mobileMemoryBytes) throws -> String {
        guard passphrase.count >= 8 else { throw SyncError.passphraseTooShort }
        let salt = MewCrypto.randomBytes(16)
        let nonce = MewCrypto.randomBytes(24)
        let key = MewCrypto.argon2id(password: Array(passphrase.utf8), salt: salt,
                                     ops: ops, memoryKiB: memoryBytes / 1024)
        let sealed = MewCrypto.xchachaSeal(
            key: key, nonce24: nonce,
            plaintext: Array(library.serialize().utf8),
            associatedData: associatedData)
        return [
            "MEWPAW-SYNC-1",
            Data(salt).base64EncodedString(),
            String(ops),
            String(memoryBytes),
            Data(nonce).base64EncodedString(),
            Data(sealed).base64EncodedString()
        ].joined(separator: "\n") + "\n"
    }

    static func open(_ text: String, passphrase: String) throws -> Library {
        guard passphrase.count >= 8 else { throw SyncError.passphraseTooShort }
        let lines = text.components(separatedBy: "\n")
            .map { $0.trimmingCharacters(in: .whitespaces) }
            .filter { !$0.isEmpty }
        guard lines.count == 6, lines[0] == "MEWPAW-SYNC-1",
              let saltData = Data(base64Encoded: lines[1]), saltData.count == 16,
              let ops = Int(lines[2]),
              let memoryBytes = Int(lines[3]),
              let nonceData = Data(base64Encoded: lines[4]), nonceData.count == 24,
              let sealedData = Data(base64Encoded: lines[5]), sealedData.count >= 16
        else { throw SyncError.malformed }
        guard ops >= 1, ops <= 10 else {
            throw SyncError.parametersRefused("work factor \(ops) is outside the safe range.")
        }
        guard memoryBytes >= 1024 * 1024 else {
            throw SyncError.parametersRefused("memory setting is below the safe minimum.")
        }
        guard memoryBytes <= 1024 * 1024 * 1024 else {
            throw SyncError.parametersRefused("memory setting is above the 1 GB safe limit.")
        }
        // Desktop seals with a large memory setting. We attempt it, but a
        // file asking for far more than a phone can hold fails labelled
        // rather than crashing the app.
        guard memoryBytes <= 384 * 1024 * 1024 else {
            throw SyncError.tooHeavy("\(memoryBytes / (1024 * 1024)) MB")
        }
        let key = MewCrypto.argon2id(password: Array(passphrase.utf8),
                                     salt: Array(saltData), ops: ops,
                                     memoryKiB: memoryBytes / 1024)
        guard let plaintext = MewCrypto.xchachaOpen(
            key: key, nonce24: Array(nonceData), sealed: Array(sealedData),
            associatedData: associatedData),
            let libraryText = String(bytes: plaintext, encoding: .utf8),
            let library = Library.parse(libraryText)
        else { throw SyncError.wrongPassphraseOrCorrupt }
        return library
    }
}

/// Optional app PIN, stored only as an Argon2id hash.
enum PINCrypto {
    static let ops = 1
    static let memoryKiB = 16 * 1024

    static func isValidPIN(_ pin: String) -> Bool {
        (4...16).contains(pin.count) && pin.allSatisfy { $0.isNumber }
    }

    static func hash(pin: String) -> String {
        let salt = MewCrypto.randomBytes(16)
        let digest = MewCrypto.argon2id(password: Array(pin.utf8), salt: salt,
                                        ops: ops, memoryKiB: memoryKiB)
        return ["MEWPAW-PIN-1", Data(salt).base64EncodedString(),
                String(ops), String(memoryKiB),
                Data(digest).base64EncodedString()].joined(separator: "\n")
    }

    static func verify(pin: String, stored: String) -> Bool {
        let lines = stored.components(separatedBy: "\n")
        guard lines.count == 5, lines[0] == "MEWPAW-PIN-1",
              let salt = Data(base64Encoded: lines[1]),
              let storedOps = Int(lines[2]), let storedMemory = Int(lines[3]),
              let expected = Data(base64Encoded: lines[4]),
              storedOps >= 1, storedOps <= 10,
              storedMemory >= 1024, storedMemory <= 256 * 1024
        else { return false }
        let digest = MewCrypto.argon2id(password: Array(pin.utf8), salt: Array(salt),
                                        ops: storedOps, memoryKiB: storedMemory)
        return MewCrypto.constantTimeEqual(digest, Array(expected))
    }
}
