Name:           libexponentialcms
Version:        0.0.2
Release:        1%{?dist}
Summary:        C client of the Exponential CMS content REST API
License:        MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
URL:            https://github.com/se7enxweb/exponentialcms-client-c
Source0:        %{url}/releases/download/v%{version}/exponentialcms-client-c-%{version}.tar.gz

BuildRequires:  gcc
BuildRequires:  cmake
BuildRequires:  pkgconfig(libcurl)
BuildRequires:  pkgconfig(ncursesw)

%description
libexponentialcms reads an Exponential CMS installation over its content REST API
(/api/content/v1). Its value types and operations are generated from the kernel's
headless contract (OpenAPI 3.1); HTTPS goes through libcurl.

%package devel
Summary:        Development files for %{name}
Requires:       %{name}%{?_isa} = %{version}-%{release}
Requires:       pkgconfig(libcurl)

%description devel
Headers, the pkg-config file, the CMake package and the manual pages of section 3
of libexponentialcms.

%package static
Summary:        Static library of %{name}
Requires:       %{name}-devel%{?_isa} = %{version}-%{release}

%description static
The static library of libexponentialcms.

%package tools
Summary:        Command line tools for the Exponential CMS content REST API
Requires:       %{name}%{?_isa} = %{version}-%{release}

%description tools
expcat prints the content of an Exponential CMS installation; expread is a curses
reader that browses its content tree.

%prep
%autosetup -n exponentialcms-client-c-%{version}

%build
%cmake -DEXP_TRANSPORT=curl
%cmake_build

%install
%cmake_install

%check
%ctest

%files
%license LICENSE-MIT LICENSE-LGPL-2.1-or-later LICENSE-GPL-2.0-or-later LICENSING.md
%doc README.md CHANGELOG.md
%{_libdir}/libexponentialcms.so.0{,.*}

%files devel
%{_includedir}/exponential/
%{_libdir}/libexponentialcms.so
%{_libdir}/pkgconfig/libexponentialcms.pc
%{_libdir}/cmake/ExponentialCMS/
%{_mandir}/man3/*.3*

%files static
%{_libdir}/libexponentialcms.a

%files tools
%{_bindir}/expcat
%{_bindir}/expread
%{_mandir}/man1/expcat.1*
%{_mandir}/man1/expread.1*

%changelog
* Thu Dec 17 2026 7x <info@se7enx.com> - 0.0.2-1
- Generated from the kernel's current core contract (schema 32822b8b68a6): every operation, GET, POST and
  DELETE, with JSON request bodies, If-None-Match and decoded problems.
* Wed Dec 16 2026 7x <info@se7enx.com> - 0.0.1-1
- First release.
