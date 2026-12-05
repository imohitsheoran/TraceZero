public class Sample8 {
    private final int value = 8;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample8().add(1));
    }
}
