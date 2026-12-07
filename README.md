# ProjekVFSSistemBerkas
DannyDwiAnggara_251011401193_03TPLP027_ProjekSistemBerkas
# Hybrid Virtual File System (VFS)

## Deskripsi Proyek
Hybrid Virtual File System (VFS) merupakan aplikasi pengelolaan file dan folder berbasis GUI yang dibuat menggunakan bahasa pemrograman C++ dan Win32 API.

Aplikasi ini menyediakan tampilan pengelolaan file yang menyerupai File Explorer Windows, dengan direktori utama bernama `VFS_Disk`.

## Fitur Utama
- Menampilkan daftar file dan folder.
- Membuat folder baru.
- Membuat file baru.
- Menghapus file dan folder.
- Mengubah nama file dan folder.
- Menyalin dan menempelkan file.
- Import file dari komputer ke VFS.
- Export file dari VFS ke komputer.
- Pencarian file dan folder.
- Menampilkan properti file.
- Navigasi antarfolder.
- Drag and Drop untuk import file.
- Membuka file menggunakan aplikasi default Windows.

## Teknologi yang Digunakan
- Bahasa Pemrograman: C++
- API: Win32 API
- IDE: Dev-C++ 5.11
- Compiler: MinGW
- Platform: Windows

## Cara Menjalankan
1. Buka repository ini.
2. Buka file `projekVFSSistemBerkas.cpp`.
3. Jalankan kode programnya.
4. Gunakan fitur yang tersedia untuk mengelola file dan folder.

## Tips Jika Compile Gagal
1. Kalian buka Tools.
2. Pilih Compiler Option
3. Di Menu General : 1. Compiler : -std=c++11
                     2. Linker : -static-libgcc -lcomctl32 -lgdi32 -lshell32 -lcomdlg32 -
                        lgdiplus

## Struktur File
- `projekVFSSistemBerkas.cpp` — Source code program.

## Pengembang
**Danny Dwi Anggara**

Teknik Informatika  
Fakultas Ilmu Komputer
Universitas Pamulang

## Catatan
Aplikasi ini mengelola file dan folder melalui direktori Windows bernama `VFS_Disk`. Aplikasi bukan virtual disk atau partisi fisik tersendiri.
