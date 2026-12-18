package com.mewlith.mewpaw

import java.math.BigInteger
import java.security.SecureRandom
import java.util.Base64

/**
 * Pure-Kotlin crypto for desktop-compatible MewPaw sync. No android.* imports
 * so JVM unit tests can run it. Implements BLAKE2b (variable output),
 * Argon2id (lanes=1, version 0x13), ChaCha20/HChaCha20, Poly1305 and
 * XChaCha20-Poly1305 (IETF construction) from the public specifications.
 * Verified against the desktop test vectors in CryptoTest.
 */
object Crypto {

    // ---------------- BLAKE2b ----------------
    private val IV = longArrayOf(
        0x6a09e667f3bcc908uL.toLong(), 0xbb67ae8584caa73buL.toLong(),
        0x3c6ef372fe94f82buL.toLong(), 0xa54ff53a5f1d36f1uL.toLong(),
        0x510e527fade682d1uL.toLong(), 0x9b05688c2b3e6c1fuL.toLong(),
        0x1f83d9abfb41bd6buL.toLong(), 0x5be0cd19137e2179uL.toLong()
    )
    private val SIGMA = arrayOf(
        intArrayOf(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15),
        intArrayOf(14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3),
        intArrayOf(11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4),
        intArrayOf(7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8),
        intArrayOf(9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13),
        intArrayOf(2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9),
        intArrayOf(12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11),
        intArrayOf(13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10),
        intArrayOf(6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5),
        intArrayOf(10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0)
    )

    private fun rotr64(x: Long, n: Int): Long = (x ushr n) or (x shl (64 - n))

    fun blake2b(data: ByteArray, outLen: Int): ByteArray {
        require(outLen in 1..64) { "BLAKE2b output length" }
        val h = IV.copyOf()
        h[0] = h[0] xor (0x01010000L xor outLen.toLong())
        val v = LongArray(16)
        val m = LongArray(16)
        var offset = 0
        var counter = 0L
        // Process all but keep the final block for the last-flag handling.
        while (true) {
            val remaining = data.size - offset
            val last = remaining <= 128
            val take = if (last) remaining else 128
            counter += take.toLong()
            for (i in 0 until 16) {
                var word = 0L
                for (j in 0 until 8) {
                    val idx = offset + i * 8 + j
                    val b = if (idx < offset + take) data[idx].toLong() and 0xFF else 0L
                    word = word or (b shl (8 * j))
                }
                m[i] = word
            }
            for (i in 0 until 8) { v[i] = h[i]; v[i + 8] = IV[i] }
            v[12] = v[12] xor counter
            // v[13] high counter word stays 0 for our sizes (< 2^64 bytes).
            if (last) v[14] = v[14].inv()
            for (round in 0 until 12) {
                val s = SIGMA[round % 10]
                g(v, 0, 4, 8, 12, m[s[0]], m[s[1]])
                g(v, 1, 5, 9, 13, m[s[2]], m[s[3]])
                g(v, 2, 6, 10, 14, m[s[4]], m[s[5]])
                g(v, 3, 7, 11, 15, m[s[6]], m[s[7]])
                g(v, 0, 5, 10, 15, m[s[8]], m[s[9]])
                g(v, 1, 6, 11, 12, m[s[10]], m[s[11]])
                g(v, 2, 7, 8, 13, m[s[12]], m[s[13]])
                g(v, 3, 4, 9, 14, m[s[14]], m[s[15]])
            }
            for (i in 0 until 8) h[i] = h[i] xor v[i] xor v[i + 8]
            if (last) break
            offset += 128
        }
        val out = ByteArray(outLen)
        for (i in 0 until outLen) {
            out[i] = ((h[i / 8] ushr (8 * (i % 8))) and 0xFF).toByte()
        }
        return out
    }

    private fun g(v: LongArray, a: Int, b: Int, c: Int, d: Int, x: Long, y: Long) {
        v[a] = v[a] + v[b] + x; v[d] = rotr64(v[d] xor v[a], 32)
        v[c] = v[c] + v[d]; v[b] = rotr64(v[b] xor v[c], 24)
        v[a] = v[a] + v[b] + y; v[d] = rotr64(v[d] xor v[a], 16)
        v[c] = v[c] + v[d]; v[b] = rotr64(v[b] xor v[c], 63)
    }

    /** Argon2 variable-length hash H'. */
    private fun hPrime(input: ByteArray, outLen: Int): ByteArray {
        val le = le32(outLen)
        if (outLen <= 64) return blake2b(le + input, outLen)
        val r = (outLen + 31) / 32 - 2
        val out = ByteArray(outLen)
        var v = blake2b(le + input, 64)
        System.arraycopy(v, 0, out, 0, 32)
        var pos = 32
        for (i in 2..r) {
            v = blake2b(v, 64)
            System.arraycopy(v, 0, out, pos, 32)
            pos += 32
        }
        val lastLen = outLen - 32 * r
        val last = blake2b(v, lastLen)
        System.arraycopy(last, 0, out, pos, lastLen)
        return out
    }

    private fun le32(v: Int): ByteArray = byteArrayOf(
        (v and 0xFF).toByte(), ((v ushr 8) and 0xFF).toByte(),
        ((v ushr 16) and 0xFF).toByte(), ((v ushr 24) and 0xFF).toByte()
    )

    // ---------------- Argon2id (lanes = 1) ----------------
    private fun fBlaMka(a: Long, b: Long): Long =
        a + b + 2L * (a and 0xFFFFFFFFL) * (b and 0xFFFFFFFFL)

    private fun gBlaMka(v: LongArray, a: Int, b: Int, c: Int, d: Int) {
        v[a] = fBlaMka(v[a], v[b]); v[d] = rotr64(v[d] xor v[a], 32)
        v[c] = fBlaMka(v[c], v[d]); v[b] = rotr64(v[b] xor v[c], 24)
        v[a] = fBlaMka(v[a], v[b]); v[d] = rotr64(v[d] xor v[a], 16)
        v[c] = fBlaMka(v[c], v[d]); v[b] = rotr64(v[b] xor v[c], 63)
    }

    private fun permute16(v: LongArray, idx: IntArray) {
        val w = LongArray(16) { v[idx[it]] }
        gBlaMka(w, 0, 4, 8, 12); gBlaMka(w, 1, 5, 9, 13)
        gBlaMka(w, 2, 6, 10, 14); gBlaMka(w, 3, 7, 11, 15)
        gBlaMka(w, 0, 5, 10, 15); gBlaMka(w, 1, 6, 11, 12)
        gBlaMka(w, 2, 7, 8, 13); gBlaMka(w, 3, 4, 9, 14)
        for (i in 0 until 16) v[idx[i]] = w[i]
    }

    private fun compress(x: LongArray, y: LongArray, old: LongArray?): LongArray {
        val r = LongArray(128) { x[it] xor y[it] }
        val z = r.copyOf()
        for (row in 0 until 8) {
            permute16(z, IntArray(16) { row * 16 + it })
        }
        for (col in 0 until 8) {
            val idx = IntArray(16)
            for (row in 0 until 8) {
                idx[row * 2] = row * 16 + col * 2
                idx[row * 2 + 1] = row * 16 + col * 2 + 1
            }
            permute16(z, idx)
        }
        val out = LongArray(128) { z[it] xor r[it] }
        if (old != null) for (i in 0 until 128) out[i] = out[i] xor old[i]
        return out
    }

    fun argon2id(password: ByteArray, salt: ByteArray, ops: Int, memKiB: Int, outLen: Int = 32): ByteArray {
        require(ops >= 1) { "ops" }
        require(memKiB >= 8) { "memory too small" }
        val lanes = 1
        val h0Input = le32(lanes) + le32(outLen) + le32(memKiB) + le32(ops) +
            le32(0x13) + le32(2) + le32(password.size) + password +
            le32(salt.size) + salt + le32(0) + le32(0)
        val h0 = blake2b(h0Input, 64)
        val segLen = memKiB / (lanes * 4)
        val total = segLen * 4
        val blocks = arrayOfNulls<LongArray>(total)
        for (i in 0 until 2) {
            val bytes = hPrime(h0 + le32(i) + le32(0), 1024)
            val block = LongArray(128)
            for (w in 0 until 128) {
                var word = 0L
                for (j in 0 until 8) {
                    word = word or ((bytes[w * 8 + j].toLong() and 0xFF) shl (8 * j))
                }
                block[w] = word
            }
            blocks[i] = block
        }
        val zero = LongArray(128)
        for (pass in 0 until ops) {
            for (slice in 0 until 4) {
                val dataIndependent = pass == 0 && slice < 2
                val input = LongArray(128)
                input[0] = pass.toLong(); input[1] = 0L; input[2] = slice.toLong()
                input[3] = total.toLong(); input[4] = ops.toLong(); input[5] = 2L
                var address: LongArray? = null
                val start = if (pass == 0 && slice == 0) 2 else 0
                for (idx in start until segLen) {
                    val cur = slice * segLen + idx
                    val prev = if (cur == 0) total - 1 else cur - 1
                    val pseudo: Long
                    if (dataIndependent) {
                        if (idx % 128 == 0 || idx == start) {
                            input[6] = input[6] + 1
                            address = compress(zero, compress(zero, input, null), null)
                        }
                        pseudo = address!![idx % 128]
                    } else {
                        pseudo = blocks[prev]!![0]
                    }
                    val j1 = pseudo and 0xFFFFFFFFL
                    val refArea: Long = if (pass == 0) {
                        if (slice == 0) (idx - 1).toLong()
                        else (slice * segLen + idx - 1).toLong()
                    } else {
                        (total - segLen + idx - 1).toLong()
                    }
                    var rel = (j1 * j1) ushr 32
                    rel = refArea - 1 - ((refArea * rel) ushr 32)
                    val startPos = if (pass > 0) {
                        if (slice == 3) 0 else (slice + 1) * segLen
                    } else 0
                    val ref = ((startPos + rel) % total).toInt()
                    val old = if (pass > 0) blocks[cur] else null
                    blocks[cur] = compress(blocks[prev]!!, blocks[ref]!!, old)
                }
            }
        }
        val finalBytes = ByteArray(1024)
        val lastBlock = blocks[total - 1]!!
        for (w in 0 until 128) {
            for (j in 0 until 8) {
                finalBytes[w * 8 + j] = ((lastBlock[w] ushr (8 * j)) and 0xFF).toByte()
            }
        }
        return hPrime(finalBytes, outLen)
    }

    // ---------------- ChaCha20 / HChaCha20 ----------------
    private fun rotl32(x: Int, n: Int): Int = (x shl n) or (x ushr (32 - n))

    private fun quarter(s: IntArray, a: Int, b: Int, c: Int, d: Int) {
        s[a] += s[b]; s[d] = rotl32(s[d] xor s[a], 16)
        s[c] += s[d]; s[b] = rotl32(s[b] xor s[c], 12)
        s[a] += s[b]; s[d] = rotl32(s[d] xor s[a], 8)
        s[c] += s[d]; s[b] = rotl32(s[b] xor s[c], 7)
    }

    private fun rounds(s: IntArray) {
        repeat(10) {
            quarter(s, 0, 4, 8, 12); quarter(s, 1, 5, 9, 13)
            quarter(s, 2, 6, 10, 14); quarter(s, 3, 7, 11, 15)
            quarter(s, 0, 5, 10, 15); quarter(s, 1, 6, 11, 12)
            quarter(s, 2, 7, 8, 13); quarter(s, 3, 4, 9, 14)
        }
    }

    private fun wordsLE(bytes: ByteArray, offset: Int, count: Int): IntArray {
        val out = IntArray(count)
        for (i in 0 until count) {
            var w = 0
            for (j in 0 until 4) {
                w = w or ((bytes[offset + i * 4 + j].toInt() and 0xFF) shl (8 * j))
            }
            out[i] = w
        }
        return out
    }

    private fun bytesLE(words: IntArray): ByteArray {
        val out = ByteArray(words.size * 4)
        for (i in words.indices) {
            for (j in 0 until 4) out[i * 4 + j] = ((words[i] ushr (8 * j)) and 0xFF).toByte()
        }
        return out
    }

    private val CONSTANTS = "expand 32-byte k".toByteArray(Charsets.US_ASCII)

    private fun chachaBlock(key: ByteArray, nonce12: ByteArray, counter: Int): ByteArray {
        val state = IntArray(16)
        System.arraycopy(wordsLE(CONSTANTS, 0, 4), 0, state, 0, 4)
        System.arraycopy(wordsLE(key, 0, 8), 0, state, 4, 8)
        state[12] = counter
        System.arraycopy(wordsLE(nonce12, 0, 3), 0, state, 13, 3)
        val working = state.copyOf()
        rounds(working)
        for (i in 0 until 16) working[i] += state[i]
        return bytesLE(working)
    }

    private fun hChaCha(key: ByteArray, nonce16: ByteArray): ByteArray {
        val state = IntArray(16)
        System.arraycopy(wordsLE(CONSTANTS, 0, 4), 0, state, 0, 4)
        System.arraycopy(wordsLE(key, 0, 8), 0, state, 4, 8)
        System.arraycopy(wordsLE(nonce16, 0, 4), 0, state, 12, 4)
        rounds(state)
        return bytesLE(intArrayOf(state[0], state[1], state[2], state[3],
            state[12], state[13], state[14], state[15]))
    }

    private fun chachaXor(key: ByteArray, nonce12: ByteArray, startCounter: Int, data: ByteArray): ByteArray {
        val out = ByteArray(data.size)
        var counter = startCounter
        var offset = 0
        while (offset < data.size) {
            val keystream = chachaBlock(key, nonce12, counter)
            counter++
            val take = minOf(64, data.size - offset)
            for (i in 0 until take) {
                out[offset + i] = (data[offset + i].toInt() xor keystream[i].toInt()).toByte()
            }
            offset += take
        }
        return out
    }

    // ---------------- Poly1305 (BigInteger for clarity) ----------------
    fun poly1305(message: ByteArray, key: ByteArray): ByteArray {
        require(key.size == 32) { "poly1305 key" }
        val clamp = BigInteger("0ffffffc0ffffffc0ffffffc0fffffff", 16)
        val r = littleEndian(key, 0, 16).and(clamp)
        val s = littleEndian(key, 16, 16)
        val p = BigInteger.ONE.shiftLeft(130).subtract(BigInteger.valueOf(5))
        var acc = BigInteger.ZERO
        var offset = 0
        while (offset < message.size) {
            val take = minOf(16, message.size - offset)
            val n = littleEndian(message, offset, take)
                .add(BigInteger.ONE.shiftLeft(8 * take))
            acc = acc.add(n).multiply(r).mod(p)
            offset += take
        }
        val tag = acc.add(s)
        val out = ByteArray(16)
        for (i in 0 until 16) {
            out[i] = tag.shiftRight(8 * i).and(BigInteger.valueOf(0xFF)).toByte()
        }
        return out
    }

    private fun littleEndian(bytes: ByteArray, offset: Int, length: Int): BigInteger {
        var value = BigInteger.ZERO
        for (i in length - 1 downTo 0) {
            value = value.shiftLeft(8)
                .add(BigInteger.valueOf((bytes[offset + i].toInt() and 0xFF).toLong()))
        }
        return value
    }

    // ---------------- XChaCha20-Poly1305 ----------------
    private fun pad16(data: ByteArray): ByteArray {
        val rem = data.size % 16
        return if (rem == 0) ByteArray(0) else ByteArray(16 - rem)
    }

    private fun le64(v: Long): ByteArray {
        val out = ByteArray(8)
        for (i in 0 until 8) out[i] = ((v ushr (8 * i)) and 0xFF).toByte()
        return out
    }

    fun xChaChaSeal(key: ByteArray, nonce24: ByteArray, plaintext: ByteArray, ad: ByteArray): ByteArray {
        val subkey = hChaCha(key, nonce24.copyOfRange(0, 16))
        val nonce12 = ByteArray(4) + nonce24.copyOfRange(16, 24)
        val polyKey = chachaBlock(subkey, nonce12, 0).copyOfRange(0, 32)
        val ciphertext = chachaXor(subkey, nonce12, 1, plaintext)
        val macData = ad + pad16(ad) + ciphertext + pad16(ciphertext) +
            le64(ad.size.toLong()) + le64(ciphertext.size.toLong())
        val tag = poly1305(macData, polyKey)
        return ciphertext + tag
    }

    /** Returns plaintext, or null if the tag does not verify. */
    fun xChaChaOpen(key: ByteArray, nonce24: ByteArray, sealed: ByteArray, ad: ByteArray): ByteArray? {
        if (sealed.size < 16) return null
        val ciphertext = sealed.copyOfRange(0, sealed.size - 16)
        val tag = sealed.copyOfRange(sealed.size - 16, sealed.size)
        val subkey = hChaCha(key, nonce24.copyOfRange(0, 16))
        val nonce12 = ByteArray(4) + nonce24.copyOfRange(16, 24)
        val polyKey = chachaBlock(subkey, nonce12, 0).copyOfRange(0, 32)
        val macData = ad + pad16(ad) + ciphertext + pad16(ciphertext) +
            le64(ad.size.toLong()) + le64(ciphertext.size.toLong())
        val expected = poly1305(macData, polyKey)
        var diff = 0
        for (i in 0 until 16) diff = diff or (expected[i].toInt() xor tag[i].toInt())
        if (diff != 0) return null
        return chachaXor(subkey, nonce12, 1, ciphertext)
    }
}

/**
 * Desktop-compatible sync blob. The vault is never included: the plaintext is
 * only the serialised library, and the associated data says so.
 *
 * Format (text lines): MEWPAW-SYNC-1 / base64 salt(16) / ops / memBytes /
 * base64 nonce(24) / base64 ciphertext. Key = Argon2id(passphrase, salt, ops,
 * memKiB = memBytes/1024, lanes=1, out=32). Cipher = XChaCha20-Poly1305 with
 * AD "mewpaw-sync-v1 vault-excluded".
 */
object SyncBlob {
    const val AD = "mewpaw-sync-v1 vault-excluded"
    // Mobile seals lighter than desktop (ops=3, 256 MiB) so phones stay usable;
    // desktop can open these. Opening a desktop blob is attempted, and a
    // failure is reported plainly rather than silently.
    const val SEAL_OPS = 2
    const val SEAL_MEM_BYTES = 64 * 1024 * 1024

    class SyncException(message: String) : Exception(message)

    fun seal(
        passphrase: String,
        libraryText: String,
        ops: Int = SEAL_OPS,
        memBytes: Int = SEAL_MEM_BYTES,
        salt: ByteArray = randomBytes(16),
        nonce: ByteArray = randomBytes(24)
    ): String {
        if (passphrase.length < 8) throw SyncException("Passphrase must be at least 8 characters.")
        checkParams(ops, memBytes.toLong())
        val key = Crypto.argon2id(
            passphrase.toByteArray(Charsets.UTF_8), salt, ops, memBytes / 1024, 32)
        val sealed = Crypto.xChaChaSeal(
            key, nonce, libraryText.toByteArray(Charsets.UTF_8),
            AD.toByteArray(Charsets.UTF_8))
        val encoder = Base64.getEncoder()
        return listOf(
            "MEWPAW-SYNC-1",
            encoder.encodeToString(salt),
            ops.toString(),
            memBytes.toString(),
            encoder.encodeToString(nonce),
            encoder.encodeToString(sealed)
        ).joinToString("\n") + "\n"
    }

    /** Returns the library text, or throws SyncException with a plain reason. */
    fun open(passphrase: String, blob: String): String {
        if (passphrase.length < 8) throw SyncException("Passphrase must be at least 8 characters.")
        val lines = blob.trim().lines().map { it.trim() }.filter { it.isNotEmpty() }
        if (lines.size < 6 || lines[0] != "MEWPAW-SYNC-1") {
            throw SyncException("This is not a MewPaw sync file.")
        }
        val decoder = Base64.getDecoder()
        val salt: ByteArray
        val nonce: ByteArray
        val sealed: ByteArray
        val ops: Int
        val memBytes: Long
        try {
            salt = decoder.decode(lines[1])
            ops = lines[2].toInt()
            memBytes = lines[3].toLong()
            nonce = decoder.decode(lines[4])
            sealed = decoder.decode(lines.subList(5, lines.size).joinToString(""))
        } catch (e: Exception) {
            throw SyncException("This sync file is damaged or incomplete.")
        }
        if (salt.size != 16 || nonce.size != 24) {
            throw SyncException("This sync file is damaged or incomplete.")
        }
        checkParams(ops, memBytes)
        val key = try {
            Crypto.argon2id(
                passphrase.toByteArray(Charsets.UTF_8), salt, ops,
                (memBytes / 1024).toInt(), 32)
        } catch (e: OutOfMemoryError) {
            throw SyncException(
                "This sync file needs more memory than this phone can give it. " +
                    "Try opening it on desktop instead.")
        }
        val plain = Crypto.xChaChaOpen(
            key, nonce, sealed, AD.toByteArray(Charsets.UTF_8))
            ?: throw SyncException("Wrong passphrase, or this sync file was changed.")
        return String(plain, Charsets.UTF_8)
    }

    /** Refuse hostile KDF parameters before allocating anything. */
    private fun checkParams(ops: Int, memBytes: Long) {
        if (ops < 1 || ops > 10) throw SyncException("Sync file asks for unsafe settings; refused.")
        if (memBytes < 1024L * 1024L || memBytes > 1024L * 1024L * 1024L) {
            throw SyncException("Sync file asks for unsafe settings; refused.")
        }
    }

    private fun randomBytes(count: Int): ByteArray {
        val bytes = ByteArray(count)
        SecureRandom().nextBytes(bytes)
        return bytes
    }
}
