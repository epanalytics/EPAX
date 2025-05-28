#!/bin/bash

KEYSTONE_DIR=$1

# Check that an argument was given
if [ "${KEYSTONE_DIR}" == "" ]
then
    echo "ERROR: Not enough arguments"
    echo "./build-keystone <path>/<to>/<keystone>/<build>"
    exit 1
fi

# Check for the existence of the Keystone directory
if [ ! -d "${KEYSTONE_DIR}" ]
then
    echo "Could not find keystone at: ${KEYSTONE_DIR}"
    exit 1
fi

# Get the directory we are running from so we can get back to it
RUN_DIR=`pwd`

# Go to keystone
cd "${KEYSTONE_DIR}"

# Build
../make-share.sh
###../make-share.sh debug
cd ../
cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_PREFIX="${KEYSTONE_DIR}" -DLLVM_TARGETS_TO_BUILD="AArch64"
###cmake -DCMAKE_BUILD_TYPE=Debug -DBUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_PREFIX="${KEYSTONE_DIR}" -DLLVM_TARGETS_TO_BUILD="AArch64"
make -j8
make install

# Go back to where we came from
cd "${RUN_DIR}"
