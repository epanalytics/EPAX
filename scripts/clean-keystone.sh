#!/bin/bash

KEYSTONE_DIR=$1

# Check that an argument was given
if [ "${KEYSTONE_DIR}" == "" ]
then
    echo "ERROR: Not enough arguments"
    echo "./clean-keystone <path>/<to>/<keystone>/<build>"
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
cd ../
make clean
cd "${KEYSTONE_DIR}"
rm -rf bin
rm -rf include
rm -rf lib


# Go back to where we came from
cd "${RUN_DIR}"
