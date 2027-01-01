# the build image: docker build -t mmi-ff-build docker
FROM debian:trixie
RUN apt-get update -qq && apt-get install -y -qq make xz-utils gcc libc6-dev python3-minimal perl > /dev/null && rm -rf /var/lib/apt/lists/*
