#!/bin/bash

CAPSTONE_DIR=$1

# Check that an argument was given
if [ "${CAPSTONE_DIR}" == "" ]
then
    echo "ERROR: Not enough arguments"
    echo "./build-capstone <path>/<to>/<capstone>"
    exit 1
fi

# Check for the existence of the Capstone directory
if [ ! -d "${CAPSTONE_DIR}" ]
then
    echo "Could not find capstone at: ${CAPSTONE_DIR}"
    exit 1
fi

# Get the directory we are running from so we can get back to it
RUN_DIR=`pwd`

# Go to capstone
cd "${CAPSTONE_DIR}"

# Build
CAPSTONE_ARCHS="aarch64" ./make.sh

# Go back to where we came from
cd "${RUN_DIR}"
