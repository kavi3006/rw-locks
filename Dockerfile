FROM alpine:latest

RUN apk add --no-cache \
    gcc \
    musl-dev \
    make \
    clang \
    clang-extra-tools

WORKDIR /app
COPY . .
RUN make

CMD ["/app/target.out"]
