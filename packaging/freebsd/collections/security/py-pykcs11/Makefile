PORTNAME=	pykcs11
DISTVERSION=	1.5.21
CATEGORIES=	security python
MASTER_SITES=	PYPI
PKGNAMEPREFIX=	${PYTHON_PKGNAMEPREFIX}

MAINTAINER=	denis@lemire.name
COMMENT=	Python bindings for PKCS11 modules
WWW=		https://github.com/LudovicRousseau/PyKCS11

LICENSE=	GPLv2+
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	${PY_SETUPTOOLS} \
		${PYTHON_PKGNAMEPREFIX}wheel>0:devel/py-wheel@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}swig>0:devel/py-swig@${PY_FLAVOR}

USES=		python
USE_PYTHON=	pep517 autoplist

.include <bsd.port.mk>
