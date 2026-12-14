pkgname=oki
pkgver=1.0.0
pkgrel=1
pkgdesc="Cool text editor in C (like nano but better)"
arch=('x86_64')
url="https://github.com/AValzzzz/moth"
license=('Apache 2.0')
depends=('glibc')
makedepends=('gcc' 'make')

build() {
    cd "$startdir"
    make
}

package() {
    cd "$startdir"
    install -Dm755 "oki" "$pkgdir/usr/bin/$pkgname"
}
