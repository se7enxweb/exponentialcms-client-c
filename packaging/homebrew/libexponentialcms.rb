# Homebrew formula of libexponentialcms (for a tap, or homebrew-core).
class Libexponentialcms < Formula
  desc "C client of the Exponential CMS content REST API"
  homepage "https://github.com/se7enxweb/exponentialcms-client-c"
  url "https://github.com/se7enxweb/exponentialcms-client-c/releases/download/v0.0.2/exponentialcms-client-c-0.0.2.tar.gz"
  sha256 "579aed0ab98df31daab76f4cda57fd12ec727f20a119c02559166bb80402e47a"
  license any_of: ["MIT", "LGPL-2.1-or-later", "GPL-2.0-or-later"]

  depends_on "cmake" => :build

  uses_from_macos "curl"
  uses_from_macos "ncurses"

  def install
    system "cmake", "-S", ".", "-B", "build", "-DEXP_TRANSPORT=curl", "-DEXP_BUILD_TESTS=OFF", *std_cmake_args
    system "cmake", "--build", "build"
    system "cmake", "--install", "build"
  end

  test do
    assert_match version.to_s, shell_output("#{bin}/expcat -V")
    (testpath/"test.c").write <<~C
      #include <exponential/exp_client.h>
      int main(void) { ExpClient *c = exp_client_new("https://www.example.com"); return c == 0; }
    C
    system ENV.cc, "test.c", "-I#{include}", "-L#{lib}", "-lexponentialcms", "-o", "test"
    system "./test"
  end
end
